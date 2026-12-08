extern int ets_printf(const char *, ...);
const unsigned int esp_app_desc[64] __attribute__((section(".rodata_desc"), used)) = { 0xABCD5432 };
void _start(void) {
    ets_printf("GATEWATCH ESP32 ROM UART\r\n");
    while (1) __asm__ volatile ("waiti 0");
}
