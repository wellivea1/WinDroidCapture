/* Compact ISO/IEC 18004 QR Code encoder (Byte mode, Versions 1..6, ECC Medium).
 * Clean-room C17 implementation for ephemeral ADB Wi-Fi QR pairing payloads. */
#ifndef AWM_QRCODEGEN_H
#define AWM_QRCODEGEN_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#define AWM_QR_MAX_SIZE 41 /* Version 6 = 41x41 modules (holds up to 106 UTF-8 bytes at ECC-M) */
typedef struct AwmQrCode {
    int size; /* 21..41 */
    uint8_t modules[AWM_QR_MAX_SIZE * AWM_QR_MAX_SIZE]; /* 1 = dark, 0 = light */
} AwmQrCode;
bool awm_qr_encode_text(const char *text, AwmQrCode *out);
bool awm_qr_get_module(const AwmQrCode *qr, int x, int y);
#endif
