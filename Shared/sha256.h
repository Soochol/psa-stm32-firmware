#pragma once
// SHA-256 (FIPS 180-4). Small and portable: used by the bootloader and the
// application to check update images, and on the host by the tests.
#include <stdint.h>
#include <stddef.h>

typedef struct {
	uint32_t state[8];
	uint64_t bytes;
	uint8_t  block[64];
	uint32_t used;
} sha256_ctx_t;

void v_Sha256_Init(sha256_ctx_t* p_ctx);
void v_Sha256_Update(sha256_ctx_t* p_ctx, const void* p_data, size_t len);
void v_Sha256_Final(sha256_ctx_t* p_ctx, uint8_t pu8_out[32]);
