// Host driver for tests/test_fw_image.py: runs Shared/ and fw_recv.c on the
// PC against data the Python side checks with hashlib/zlib/fw_pack.
//
//   fw_host sha FILE            SHA-256 of FILE, hex
//   fw_host crc FILE            CRC-32 of FILE, hex
//   fw_host hdr FILE            e_FwImg_Check_Header of an update image
//   fw_host vec SP PC           b_FwImg_Vectors_Valid (hex arguments)
//   fw_host recv IMG OUT        fw_recv driven by commands on stdin, one per line:
//                                 begin | data OFF LEN | rawdata OFF HEXBYTES |
//                                 end | abort | failwrite N (N-th write from now fails)
//                               prints "<result> <received> <state>" per command;
//                               the committed file is written to OUT.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fw_image.h"
#include "sha256.h"
#include "fw_recv.h"

static uint8_t* load(const char* path, long* size){
	FILE* f = fopen(path, "rb");
	if(!f){ perror(path); exit(2); }
	fseek(f, 0, SEEK_END);
	*size = ftell(f);
	fseek(f, 0, SEEK_SET);
	uint8_t* p = malloc(*size ? *size : 1);
	if(fread(p, 1, *size, f) != (size_t)*size){ perror(path); exit(2); }
	fclose(f);
	return p;
}

// Memory store: tmp grows on write; commit moves it to the committed copy.
static uint8_t tmp[2 << 20], bin[2 << 20];
static long tmp_n = -1, bin_n = -1;
static int fail_in = 0;

static bool st_open(void* c){ (void)c; tmp_n = 0; return true; }
static bool st_write(void* c, const void* p, uint32_t n){
	(void)c;
	if(fail_in > 0 && --fail_in == 0) return false;
	if(tmp_n < 0) return false;
	memcpy(&tmp[tmp_n], p, n);
	tmp_n += n;
	return true;
}
static bool st_commit(void* c){ (void)c; memcpy(bin, tmp, tmp_n); bin_n = tmp_n; tmp_n = -1; return true; }
static void st_discard(void* c){ (void)c; tmp_n = -1; }

static int recv(const char* img_path, const char* out_path){
	long n;
	uint8_t* img = load(img_path, &n);
	const fw_store_t store = { st_open, st_write, st_commit, st_discard, NULL };
	fw_recv_t rx;
	v_FwRecv_Init(&rx, &store);
	char line[1024];
	while(fgets(line, sizeof(line), stdin)){
		char cmd[16] = {0}, hex[700] = {0};
		unsigned long a = 0, b = 0;
		int r = -1;
		if(sscanf(line, "%15s", cmd) != 1) continue;
		if(!strcmp(cmd, "begin")){
			r = e_FwRecv_Begin(&rx, img, sizeof(fw_image_hdr_t));
		}else if(!strcmp(cmd, "data") && sscanf(line, "%*s %lu %lu", &a, &b) == 2){
			r = e_FwRecv_Data(&rx, a, img + sizeof(fw_image_hdr_t) + a, b);
		}else if(!strcmp(cmd, "rawdata") && sscanf(line, "%*s %lu %699s", &a, hex) == 2){
			uint8_t d[350];
			size_t k = strlen(hex) / 2;
			for(size_t i = 0; i < k; i++) sscanf(&hex[2*i], "%2hhx", &d[i]);
			r = e_FwRecv_Data(&rx, a, d, k);
		}else if(!strcmp(cmd, "end")){
			r = e_FwRecv_End(&rx);
		}else if(!strcmp(cmd, "abort")){
			v_FwRecv_Abort(&rx);
			r = 0;
		}else if(!strcmp(cmd, "failwrite") && sscanf(line, "%*s %lu", &a) == 1){
			fail_in = (int)a;
			r = 0;
		}
		printf("%d %u %d\n", r, (unsigned)rx.received, (int)rx.state);
	}
	if(bin_n >= 0){
		FILE* f = fopen(out_path, "wb");
		fwrite(bin, 1, bin_n, f);
		fclose(f);
	}
	return 0;
}

int main(int argc, char** argv){
	if(argc >= 3 && !strcmp(argv[1], "sha")){
		long n; uint8_t* p = load(argv[2], &n);
		sha256_ctx_t c; uint8_t out[32];
		v_Sha256_Init(&c);
		// Uneven pieces, to exercise the block buffering.
		for(long i = 0, step = 1; i < n; i += step, step = step * 3 % 97 + 1){
			v_Sha256_Update(&c, p + i, (size_t)((i + step > n) ? n - i : step));
		}
		v_Sha256_Final(&c, out);
		for(int i = 0; i < 32; i++) printf("%02x", out[i]);
		printf("\n");
		return 0;
	}
	if(argc >= 3 && !strcmp(argv[1], "crc")){
		long n; uint8_t* p = load(argv[2], &n);
		printf("%08x\n", (unsigned)u32_FwImg_Crc32(0, p, (size_t)n));
		return 0;
	}
	if(argc >= 3 && !strcmp(argv[1], "hdr")){
		long n; uint8_t* p = load(argv[2], &n);
		fw_image_hdr_t h;
		memset(&h, 0, sizeof(h));
		memcpy(&h, p, n < (long)sizeof(h) ? (size_t)n : sizeof(h));
		printf("%d\n", (int)e_FwImg_Check_Header(&h, (uint32_t)n));
		return 0;
	}
	if(argc >= 4 && !strcmp(argv[1], "vec")){
		printf("%d\n", (int)b_FwImg_Vectors_Valid(strtoul(argv[2], 0, 16), strtoul(argv[3], 0, 16)));
		return 0;
	}
	if(argc >= 4 && !strcmp(argv[1], "recv")) return recv(argv[2], argv[3]);
	fprintf(stderr, "usage: see the top of tests/fw_host.c\n");
	return 2;
}
