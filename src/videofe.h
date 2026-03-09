#ifndef VIDEOFE_H
#define VIDEOFE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct videofe_context videofe_context;

typedef void (*videofe_FrameFillCallback)(
	int pass,
	int frame,
	uint8_t *rgba,
	int width,
	int height,
	int stride,
	void *user_data);

void videofe_init(int *argc, char ***argv);

videofe_context *videofe_context_create(
	int width,
	int height,
	int fps,
	int duration_sec);

void videofe_context_destroy(
	videofe_context *ctx);

int videofe_run_pass(
	videofe_context *ctx,
	int pass,
	videofe_FrameFillCallback cb,
	void *user_data);

#ifdef __cplusplus
}
#endif

#endif
