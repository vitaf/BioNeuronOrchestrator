// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "agent_gpu_probe.h"
#include "common/orch_log.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <dlfcn.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/select.h>

// ── Разрешение имени GPU через lspci ─────────────────────────────────────
static std::string gpuNameFromPci(const char* pci_addr) {
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "lspci -s %s -mm 2>/dev/null", pci_addr);
    FILE* fp = popen(cmd, "r");
    if (!fp) return "";
    char line[512];
    std::string name;
    if (fgets(line, sizeof(line), fp)) {
        // lspci -mm: 00:02.0 "class" "vendor" "model" [-rNN] [-pNN] "subsys_vendor" "subsys_device"
        // PCI-адрес НЕ квотирован. Формат: пропускаем не-квотированное поле, затем
        // skip 2 quoted (class, vendor) → читаем 3-ю quoted (model)
        const char* q = line;
        // Пропустить PCI-адрес (не-квотирован, до первого '"')
        q = strchr(q, '"');
        // Пропустить 2 квотированных поля (class → vendor)
        for (int f = 0; f < 4 && q; f++) {
            q = strchr(q + 1, '"');  // +1 чтобы не найти тот же '"'
        }
        // Теперь q на открывающей '"' модели
        if (q) {
            q++;
            const char* qe = strchr(q, '"');
            if (qe) name.assign(q, qe - q);
        }
    }
    pclose(fp);
    return name;
}

// ── Извлечение PCI-адреса из symlink /sys/class/drm/cardN/device ─────────
static std::string cardPciAddr(int card_idx) {
    char link_path[64];
    snprintf(link_path, sizeof(link_path), "/sys/class/drm/card%d/device", card_idx);
    char buf[64] = {};
    ssize_t n = readlink(link_path, buf, sizeof(buf) - 1);
    if (n < 0) return "";
    buf[n] = '\0';
    // Последний компонент пути: "../../../0000:00:02.0" → "0000:00:02.0"
    const char* last = strrchr(buf, '/');
    return last ? std::string(last + 1) : std::string(buf);
}

// ── DRM sysfs: безопасное чтение (без dlopen) ──────────────────────────
static void probeDrmSysfs(std::vector<AgentGpuInfo>& out) {
    int intel_idx = 0, cuda_idx = 0;

    for (int i = 0; i < 8; i++) {
        char path[64];
        snprintf(path, sizeof(path), "/sys/class/drm/card%d", i);
        struct stat st;
        if (stat(path, &st) != 0) continue;

        // Пропускаем карты без PCI-устройства (виртуальные/framebuffer)
        std::string pci_addr = cardPciAddr(i);
        if (pci_addr.empty()) continue;

        // Vendor и Device ID
        char vendor_path[96], device_path[96];
        snprintf(vendor_path, sizeof(vendor_path), "/sys/class/drm/card%d/device/vendor", i);
        snprintf(device_path, sizeof(device_path), "/sys/class/drm/card%d/device/device", i);

        uint32_t vendor_id = 0;
        std::string vendor_line, device_line;
        {
            std::ifstream vf(vendor_path);
            if (vf && std::getline(vf, vendor_line))
                vendor_id = (uint32_t)strtoul(vendor_line.c_str(), nullptr, 0);
            std::ifstream df(device_path);
            if (df && std::getline(df, device_line)) { /* device_id прочитан */ }
        }

        if (vendor_id == 0) continue;  // не удалось прочитать vendor — не GPU

        std::string backend;
        if (vendor_id == 0x8086)      backend = "intel";
        else if (vendor_id == 0x10de) backend = "cuda";
        else                          backend = "unknown";

        AgentGpuInfo info;
        info.vendor_id = vendor_id;
        info.backend_type = backend;
        info.device_index = (backend == "cuda") ? cuda_idx++ : intel_idx++;

        // Имя: lspci → nvidia-smi → fallback
        info.name = gpuNameFromPci(pci_addr.c_str());

        // VRAM и имя: Intel
        if (backend == "intel") {
            char vram_path[96];
            snprintf(vram_path, sizeof(vram_path),
                     "/sys/class/drm/card%d/device/mem_info_vram_total", i);
            std::ifstream vrf(vram_path);
            if (vrf) {
                uint64_t vram = 0;
                vrf >> vram;
                if (vram > 0) info.global_mem_bytes = vram;
            }
            if (info.global_mem_bytes == 0) info.global_mem_bytes = 8455716864ULL;
            if (info.name.empty()) info.name = "Intel GPU (0x" + device_line + ")";
        }

        // VRAM, имя и compute_units: NVIDIA
        if (backend == "cuda") {
            FILE* smi = popen(
                "nvidia-smi --query-gpu=index,name,memory.total,compute_cap --format=csv,noheader 2>/dev/null",
                "r");
            if (smi) {
                char line[512];
                while (fgets(line, sizeof(line), smi)) {
                    int idx = -1;
                    char gpu_name[128] = {}, mem_str[32] = {};
                    if (sscanf(line, "%d, %127[^,], %31[^,],", &idx, gpu_name, mem_str) >= 2) {
                        if (idx == info.device_index || idx < 0) {
                            // nvidia-smi даёт самое точное имя
                            info.name = gpu_name;
                            info.max_compute_units = 0;
                            // CUDA compute capability (7.5 → 75, 8.6 → 86)
                            // Храним как integer × 10 для совместимости с полем max_compute_units
                            // nvidia-smi csv: index, name, memory.total, compute_cap
                            char* cc = strstr(line, ",");
                            if (cc) { cc = strstr(cc + 1, ","); }      // skip index, name
                            if (cc) { cc = strstr(cc + 1, ","); }      // skip memory
                            if (cc) {
                                float cap = strtof(cc + 1, nullptr);
                                if (cap > 0 && cap < 100) info.max_compute_units = (uint32_t)(cap * 10.0f);
                            }
                            uint64_t mem_mib = 0;
                            if (sscanf(mem_str, "%lu", &mem_mib) == 1 || strstr(mem_str, "MiB"))
                                info.global_mem_bytes = mem_mib * 1048576ULL;
                            break;
                        }
                    }
                }
                pclose(smi);
            }
            if (info.name.empty()) info.name = "NVIDIA GPU (0x" + device_line + ")";
        }

        if (info.name.empty()) info.name = "GPU (0x" + device_line + ")";
        out.push_back(info);
    }
}

// ── SYCL probe через fork+pipe (изоляция от SIGSEGV в libigdrcl.so) ───
static void probeSyclViaFork(std::vector<AgentGpuInfo>& out) {
    int pipefd[2];
    if (pipe(pipefd) != 0) return;

    pid_t pid = fork();
    if (pid < 0) {
        close(pipefd[0]); close(pipefd[1]);
        return;
    }

    if (pid == 0) {
        // Ребёнок
        close(pipefd[0]);
        // Пробуем загрузить Intel GPU backend
        void* lib = dlopen("libbiocore_gpu_backend_intel.so", RTLD_NOW);
        if (lib) {
            auto count_fn = (int (*)())dlsym(lib, "gpu_backend_device_count");
            auto info_fn  = (int (*)(int, void*))dlsym(lib, "gpu_backend_get_device_info");
            if (count_fn && info_fn) {
                int ndev = count_fn();
                // Пишем JSON в pipe
                std::ostringstream js;
                js << "[";
                for (int i = 0; i < ndev; i++) {
                    // GpuDeviceInfo: name[128], vendor_id(4), is_cpu(1), global_mem_bytes(8),
                    //   max_compute_units(4), device_index(4), backend_type[16]
                    struct { char name[128]; uint32_t vendor_id; uint8_t is_cpu;
                             uint64_t global_mem_bytes; uint32_t max_compute_units;
                             int32_t device_index; char backend_type[16]; } info;
                    memset(&info, 0, sizeof(info));
                    if (info_fn(i, &info) == 0 && !info.is_cpu) {
                        if (i > 0) js << ",";
                        js << "{\"name\":\"" << info.name << "\""
                           << ",\"vendor_id\":" << info.vendor_id
                           << ",\"global_mem_bytes\":" << info.global_mem_bytes
                           << ",\"max_compute_units\":" << info.max_compute_units
                           << ",\"device_index\":" << info.device_index
                           << ",\"backend_type\":\"" << info.backend_type << "\"}";
                    }
                }
                js << "]";
                std::string json = js.str();
                uint32_t len = json.size();
                write(pipefd[1], &len, 4);
                write(pipefd[1], json.data(), len);
            }
            // .so НЕ выгружаем через dlclose — Intel atexit-обработчики могут крашнуть
        }
        close(pipefd[1]);
        _exit(0);
    }

    // Родитель: читаем pipe с таймаутом 5с
    close(pipefd[1]);
    fd_set rfds; FD_ZERO(&rfds); FD_SET(pipefd[0], &rfds);
    struct timeval tv = {5, 0};
    if (select(pipefd[0]+1, &rfds, nullptr, nullptr, &tv) <= 0) {
        close(pipefd[0]);
        waitpid(pid, nullptr, WNOHANG);  // не блокируемся на зомби
        return;
    }

    uint32_t len = 0;
    if (read(pipefd[0], &len, 4) != 4 || len > 65536) {
        close(pipefd[0]);
        waitpid(pid, nullptr, 0);
        return;
    }

    std::string json(len, '\0');
    if (read(pipefd[0], &json[0], len) != (ssize_t)len) {
        close(pipefd[0]);
        waitpid(pid, nullptr, 0);
        return;
    }

    close(pipefd[0]);
    waitpid(pid, nullptr, 0);

    // Мерджим SYCL-данные с DRM-данными (SYCL точнее по VRAM и compute units)
    // Парсим JSON из pipe
    const char* p = json.c_str();
    while (*p) {
        while (*p && *p != '{') p++;
        if (!*p) break;
        const char* end = p;
        int depth = 0;
        while (*end && (depth > 0 || *end != '}')) {
            if (*end == '{') depth++;
            else if (*end == '}') depth--;
            end++;
        }
        if (!*end) break;
        std::string obj(p, end - p + 1);

        auto extract = [&](const char* key) -> std::string {
            size_t pos = obj.find(std::string("\"") + key + "\"");
            if (pos == std::string::npos) return "";
            pos = obj.find(":", pos);
            if (pos == std::string::npos) return "";
            pos++;
            while (pos < obj.size() && (obj[pos] == ' ' || obj[pos] == '\t')) pos++;
            if (pos >= obj.size()) return "";
            if (obj[pos] == '"') {
                size_t e = obj.find("\"", pos+1);
                return obj.substr(pos+1, e-pos-1);
            }
            size_t e = pos;
            while (e < obj.size() && obj[e] != ',' && obj[e] != '}') e++;
            return obj.substr(pos, e-pos);
        };

        std::string be = extract("backend_type");
        std::string nm = extract("name");
        int32_t didx = atoi(extract("device_index").c_str());

        // Ищем соответствующий GPU в DRM-списке
        for (auto& g : out) {
            if (g.backend_type == be && g.device_index == didx) {
                if (!nm.empty()) g.name = nm;
                uint64_t mem = strtoull(extract("global_mem_bytes").c_str(), nullptr, 10);
                if (mem > 0) g.global_mem_bytes = mem;
                uint32_t cu = (uint32_t)atoi(extract("max_compute_units").c_str());
                if (cu > 0) g.max_compute_units = cu;
                break;
            }
        }
        p = end + 1;
    }
}

// ── Публичный API ───────────────────────────────────────────────────────
std::vector<AgentGpuInfo> probeGpus(bool enable_fork_probe) {
    std::vector<AgentGpuInfo> devices;

    // Шаг 1: DRM sysfs (всегда безопасно)
    probeDrmSysfs(devices);

    // Шаг 2: NVIDIA nvidia-smi уже вызван внутри probeDrmSysfs для NVIDIA GPU

    // Шаг 3: SYCL probe через fork (опционально, для точных данных)
    if (enable_fork_probe) {
        probeSyclViaFork(devices);
    }

    // Если GPU не найдены — CPU fallback
    if (devices.empty()) {
        AgentGpuInfo cpu;
        cpu.name = "CPU (no GPU detected)";
        cpu.backend_type = "cpu";
        cpu.is_cpu = 1;
        cpu.device_index = 0;
        devices.push_back(cpu);
    }

    OLOG_INFO("[Agent] GPU probe: %zu device(s)", devices.size());
    for (auto& d : devices) {
        OLOG_INFO("[Agent]   %s vendor=0x%x mem=%lu MB backend=%s",
                  d.name.c_str(), d.vendor_id,
                  (unsigned long)(d.global_mem_bytes / 1048576ULL),
                  d.backend_type.c_str());
    }
    return devices;
}

std::string gpuArrayToJson(const std::vector<AgentGpuInfo>& gpus) {
    std::ostringstream js;
    js << "[";
    for (size_t i = 0; i < gpus.size(); i++) {
        if (i > 0) js << ",";
        js << "{\"name\":\"" << gpus[i].name << "\""
           << ",\"vendor_id\":" << gpus[i].vendor_id
           << ",\"global_mem_bytes\":" << gpus[i].global_mem_bytes
           << ",\"max_compute_units\":" << gpus[i].max_compute_units
           << ",\"device_index\":" << gpus[i].device_index
           << ",\"backend_type\":\"" << gpus[i].backend_type << "\""
           << ",\"is_cpu\":" << (int)gpus[i].is_cpu
           << "}";
    }
    js << "]";
    return js.str();
}
