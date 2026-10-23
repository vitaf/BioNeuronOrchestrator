// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// F2: Fuzz-тест для json_parser — key-value extraction из случайного JSON.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unistd.h>
#include <signal.h>
#include <setjmp.h>
#include <chrono>

#include "../common/json_parser.h"

// Встроенный xorshift32 (без зависимости от StudioTestBench)
static uint32_t xorshift32(uint32_t& s) { s^=s<<13; s^=s>>17; s^=s<<5; return s; }

int main(int argc, char** argv) {
    int iters = 10000;
    if (argc > 1) iters = atoi(argv[1]);
    int crashes = 0;
    uint32_t rng = 12345;
    char buf[4096];

    printf("[fuzz:json_parser] %d iterations\n", iters);
    for (int i = 0; i < iters; i++) {
        size_t len = 1 + (xorshift32(rng) % 4095);
        for (size_t j = 0; j < len; j++) buf[j] = (char)(32 + (xorshift32(rng) % 95));
        buf[len] = '\0';

        // Вызываем все extractors — они не должны крашиться на любом вводе
        json_parser::get_string(buf, "key");
        json_parser::get_int(buf, "key");
        json_parser::get_float(buf, "key");
        json_parser::get_bool(buf, "key");
        json_parser::get_raw(buf, "key");
        json_parser::has_key(buf, "key");
        // Злые ключи: пустая строка, binary, переполнение
        json_parser::get_string(buf, "");
        json_parser::get_string(buf, "\x00\xFF\xFE");
        json_parser::get_int(buf, "");
        json_parser::get_int(buf, "\x00\xFF\xFE");
        json_parser::get_float(buf, "");
        json_parser::get_bool(buf, "");

        if (i % 1000 == 0) printf("  %d/%d (crashes=%d)\n", i, iters, crashes);
    }

    printf("\n=== JSON Parser Fuzz: %d crashes ===\n", crashes);
    return crashes > 0 ? 1 : 0;
}
