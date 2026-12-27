#pragma once
#include "esp_err.h"

esp_err_t medomax_interpreter_init(void);
esp_err_t medomax_interpreter_exec(const char *code, char *out_buf, size_t out_len);
void medomax_interpreter_deinit(void);