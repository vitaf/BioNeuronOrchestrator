// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.
// agent_gpu_probe.h — безопасное обнаружение GPU (без dlopen в процессе агента)

#pragma once
#include <string>
#include <vector>
#include <cstdint>

struct AgentGpuInfo {
    std::string name;
    uint32_t    vendor_id = 0;         // PCI vendor ID (0x8086=Intel, 0x10de=NVIDIA)
    uint64_t    global_mem_bytes = 0;  // VRAM
    uint32_t    max_compute_units = 0;
    int32_t     device_index = 0;      // 0-based per backend
    std::string backend_type;          // "intel", "cuda", "unknown"
    uint8_t     is_cpu = 0;            // 1 = CPU fallback (no GPU found)
};

// Безопасный probe: DRM sysfs + nvidia-smi + (опционально) SYCL через fork.
// НЕ загружает GPU .so в процессе агента — Intel libigdrcl.so нестабилен.
std::vector<AgentGpuInfo> probeGpus(bool enable_fork_probe = true);

// Сериализация в JSON-массив для регистрации в оркестраторе
std::string gpuArrayToJson(const std::vector<AgentGpuInfo>& gpus);
