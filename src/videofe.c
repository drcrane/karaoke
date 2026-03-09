#include "videofe.h"

#include <gst/gst.h>
#include <gst/app/gstappsrc.h>

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#define STRIDE(ctx) ((ctx)->width * 4)
#define FRAME_SIZE(ctx) (STRIDE(ctx) * (ctx)->height)
#define TOTAL_FRAMES(ctx) ((ctx)->fps * (ctx)->duration_sec)

/* These names MUST stay exactly as-is */
#define GST_X264_ENC_PASS_PASS1 0x11
#define GST_X264_ENC_PASS_PASS2 0x12
#define GST_X264_ENC_PASS_PASS3 0x13


struct videofe_context {
	int width;
	int height;
	int fps;
	int duration_sec;

	int stride;
	int frame_size;
	int total_frames;
};

typedef struct {
	int pass;
	int frame;

	videofe_context *ctx;

	videofe_FrameFillCallback cb;
	void *user_data;

} videofe_encoder_context;


static void videofe_free_frame(gpointer data) {
	free(data);
}


static void videofe_need_data(GstElement * appsrc, guint unused, gpointer user_data) {
	videofe_encoder_context *enc = user_data;
	videofe_context *ctx = enc->ctx;

	if (enc->frame >= ctx->total_frames)
	{
		gst_app_src_end_of_stream(GST_APP_SRC(appsrc));
		return;
	}

	uint8_t *frame_data = malloc(ctx->frame_size);

	enc->cb(
		enc->pass,
		enc->frame,
		frame_data,
		ctx->width,
		ctx->height,
		ctx->stride,
		enc->user_data
	);

	GstBuffer *buffer = gst_buffer_new_wrapped_full(
		GST_MEMORY_FLAG_PHYSICALLY_CONTIGUOUS,
		frame_data,
		ctx->frame_size,
		0,
		ctx->frame_size,
		frame_data,
		videofe_free_frame
	);

	GST_BUFFER_PTS(buffer) =
		gst_util_uint64_scale(enc->frame, GST_SECOND, ctx->fps);

	GST_BUFFER_DURATION(buffer) =
		gst_util_uint64_scale(1, GST_SECOND, ctx->fps);

	gst_app_src_push_buffer(GST_APP_SRC(appsrc), buffer);

	enc->frame++;
}


static gboolean videofe_bus_call(GstBus * bus, GstMessage * msg, gpointer data) {
	GMainLoop * loop = data;

	switch (GST_MESSAGE_TYPE(msg))
	{
	case GST_MESSAGE_EOS:
		g_main_loop_quit(loop);
		break;

	case GST_MESSAGE_ERROR:
	{
		GError *err;
		gchar *debug;

		gst_message_parse_error(msg, &err, &debug);

		g_printerr("Error: %s\n", err->message);

		g_error_free(err);
		g_free(debug);

		g_main_loop_quit(loop);
		break;
	}

	default:
		break;
	}

	return TRUE;
}


void videofe_init(int *argc, char ***argv)
{
	gst_init(argc, argv);
}


videofe_context *videofe_context_create(int width, int height, int fps, int duration_sec) {
	videofe_context * ctx = calloc(1, sizeof(*ctx));

	ctx->width = width;
	ctx->height = height;
	ctx->fps = fps;
	ctx->duration_sec = duration_sec;

	ctx->stride = width * 4;
	ctx->frame_size = ctx->stride * height;
	ctx->total_frames = fps * duration_sec;

	return ctx;
}


void videofe_context_destroy(videofe_context *ctx)
{
	free(ctx);
}


int videofe_run_pass(videofe_context * ctx, int pass, videofe_FrameFillCallback cb, void * user_data) {
	GstElement * pipeline;
	GstElement * appsrc;
	GstElement * convert;
	GstElement * capsfilter;
	GstElement * queue;
	GstElement * enc;
	GstElement * parse;
	GstElement * mux;
	GstElement * sink;

	GstBus * bus;
	GMainLoop * loop;

	videofe_encoder_context enc_ctx = {0};

	enc_ctx.pass = pass;
	enc_ctx.frame = 0;
	enc_ctx.ctx = ctx;
	enc_ctx.cb = cb;
	enc_ctx.user_data = user_data;

	appsrc = gst_element_factory_make("appsrc", "src");
	convert = gst_element_factory_make("videoconvert", "conv");
	capsfilter = gst_element_factory_make("capsfilter", "filter");
	queue = gst_element_factory_make("queue", "queue");
	enc = gst_element_factory_make("x264enc", "enc");
	parse = gst_element_factory_make("h264parse", "parse");
	mux = gst_element_factory_make("mp4mux", "mux");
	sink = gst_element_factory_make("filesink", "sink");

	pipeline = gst_pipeline_new("videofe_encoder");

	if (!pipeline || !appsrc || !convert || !capsfilter ||
		!queue || !enc || !parse || !mux || !sink)
	{
		g_error("Failed to create pipeline elements");
		return -1;
	}

	GstCaps * caps = gst_caps_new_simple(
		"video/x-raw",
		"format", G_TYPE_STRING, "RGBA",
		"width", G_TYPE_INT, ctx->width,
		"height", G_TYPE_INT, ctx->height,
		"framerate", GST_TYPE_FRACTION, ctx->fps, 1,
		NULL);

	g_object_set(
		appsrc,
		"caps", caps,
		"format", GST_FORMAT_TIME,
		"is-live", FALSE,
		"block", TRUE,
		NULL);

	gst_caps_unref(caps);

	GstCaps * yuv_caps = gst_caps_new_simple(
		"video/x-raw",
		"format", G_TYPE_STRING, "I420",
		NULL);

	g_object_set(capsfilter, "caps", yuv_caps, NULL);
	gst_caps_unref(yuv_caps);

	if (pass == 1) {
		g_object_set(enc,
			"pass", GST_X264_ENC_PASS_PASS1,
			"multipass-cache-file", "x264_stats.log",
			"bitrate", 5000,
			"speed-preset", 1,
			NULL);

		g_object_set(sink, "location", "/dev/null", NULL);
	} else {
		g_object_set(enc,
			"pass", GST_X264_ENC_PASS_PASS2,
			"multipass-cache-file", "x264_stats.log",
			"bitrate", 5000,
			"speed-preset", 1,
			NULL);

		g_object_set(sink, "location", "output.mp4", NULL);
	}

	gst_bin_add_many(
		GST_BIN(pipeline),
		appsrc,
		convert,
		capsfilter,
		queue,
		enc,
		parse,
		mux,
		sink,
		NULL);

	if (!gst_element_link_many(
		appsrc,
		convert,
		capsfilter,
		queue,
		enc,
		parse,
		mux,
		sink,
		NULL))
	{
		g_error("Pipeline linking failed");
	}

	g_signal_connect(
		appsrc,
		"need-data",
		G_CALLBACK(videofe_need_data),
		&enc_ctx);

	loop = g_main_loop_new(NULL, FALSE);

	bus = gst_pipeline_get_bus(GST_PIPELINE(pipeline));
	gst_bus_add_watch(bus, videofe_bus_call, loop);
	gst_object_unref(bus);

	gst_element_set_state(pipeline, GST_STATE_PLAYING);

	g_main_loop_run(loop);

	gst_element_set_state(pipeline, GST_STATE_NULL);

	gst_object_unref(pipeline);
	g_main_loop_unref(loop);

	return 0;
}
