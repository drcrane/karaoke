#include <gst/gst.h>
#include <gst/app/gstappsrc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define WIDTH 1280
#define HEIGHT 720
#define FPS 25
#define DURATION_SEC 180
#define TOTAL_FRAMES (FPS * DURATION_SEC)

#define STRIDE (WIDTH*4)
#define FRAME_SIZE (STRIDE*HEIGHT)

#define GST_X264_ENC_PASS_PASS1 0x11
#define GST_X264_ENC_PASS_PASS2 0x12
#define GST_X264_ENC_PASS_PASS3 0x13

typedef void (*FrameFillCallback)(
	int pass,
	int frame,
	uint8_t *rgba,
	int width,
	int height,
	int stride,
	void *user_data);

typedef struct
{
	int pass;
	int frame;
	FrameFillCallback cb;
	void *user_data;
} EncoderContext;

static void free_frame(gpointer data)
{
	free(data);
}

static void need_data(GstElement *appsrc, guint unused, gpointer user_data)
{
	EncoderContext *ctx = user_data;

	if (ctx->frame >= TOTAL_FRAMES)
	{
		gst_app_src_end_of_stream(GST_APP_SRC(appsrc));
		return;
	}

	uint8_t *frame_data = malloc(FRAME_SIZE);

	ctx->cb(
		ctx->pass,
		ctx->frame,
		frame_data,
		WIDTH,
		HEIGHT,
		STRIDE,
		ctx->user_data
	);

	GstBuffer *buffer = gst_buffer_new_wrapped_full(
		GST_MEMORY_FLAG_PHYSICALLY_CONTIGUOUS,
		frame_data,
		FRAME_SIZE,
		0,
		FRAME_SIZE,
		frame_data,
		free_frame
	);

	GST_BUFFER_PTS(buffer) =
		gst_util_uint64_scale(ctx->frame, GST_SECOND, FPS);

	GST_BUFFER_DURATION(buffer) =
		gst_util_uint64_scale(1, GST_SECOND, FPS);

	gst_app_src_push_buffer(GST_APP_SRC(appsrc), buffer);

	ctx->frame++;
}

static gboolean bus_call(GstBus *bus, GstMessage *msg, gpointer data)
{
	GMainLoop *loop = data;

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

static int run_pass(int pass, FrameFillCallback cb, void * user_data)
{
	GstElement *pipeline;
	GstElement *appsrc;
	GstElement *convert;
	GstElement *capsfilter;
	GstElement *queue;
	GstElement *enc;
	GstElement *parse;
	GstElement *mux;
	GstElement *sink;

	GstBus *bus;
	GMainLoop *loop;

	EncoderContext ctx = {0};
	ctx.pass = pass;
	ctx.frame = 0;
	ctx.cb = cb;
	ctx.user_data = user_data;

	appsrc = gst_element_factory_make("appsrc", "src");
	convert = gst_element_factory_make("videoconvert", "conv");
	capsfilter = gst_element_factory_make("capsfilter", "filter");
	queue = gst_element_factory_make("queue", "queue");
	enc = gst_element_factory_make("x264enc", "enc");
	parse = gst_element_factory_make("h264parse", "parse");
	mux = gst_element_factory_make("mp4mux", "mux");
	sink = gst_element_factory_make("filesink", "sink");

	pipeline = gst_pipeline_new("encoder");

	if (!pipeline || !appsrc || !convert || !capsfilter || !queue || !enc || !parse || !mux || !sink)
	{
		g_error("Failed to create pipeline elements");
		return -1;
	}

	GstCaps *caps = gst_caps_new_simple(
		"video/x-raw",
		"format", G_TYPE_STRING, "RGBA",
		"width", G_TYPE_INT, WIDTH,
		"height", G_TYPE_INT, HEIGHT,
		"framerate", GST_TYPE_FRACTION, FPS, 1,
		NULL);
	g_object_set(appsrc,
		"caps", caps,
		"format", GST_FORMAT_TIME,
		"is-live", FALSE,
		"block", TRUE,
		NULL);
	gst_caps_unref(caps);

	GstCaps *yuv_caps = gst_caps_new_simple(
		"video/x-raw",
		"format", G_TYPE_STRING, "I420",
		NULL);
	g_object_set(capsfilter, "caps", yuv_caps, NULL);
	gst_caps_unref(yuv_caps);

	if (pass == 1)
	{
		g_object_set(enc,
			"pass", GST_X264_ENC_PASS_PASS1,
			"multipass-cache-file", "x264_stats.log",
			"bitrate", 5000,
			"speed-preset", 1,
			NULL);

		g_object_set(sink, "location", "/dev/null", NULL);
	}
	else
	{
		g_object_set(enc,
			"pass", GST_X264_ENC_PASS_PASS2,
			"multipass-cache-file", "x264_stats.log",
			"bitrate", 5000,
			"speed-preset", 1,
			NULL);

		g_object_set(sink, "location", "output.mp4", NULL);
	}

	gst_bin_add_many(GST_BIN(pipeline),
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

	g_signal_connect(appsrc, "need-data", G_CALLBACK(need_data), &ctx);

	loop = g_main_loop_new(NULL, FALSE);

	bus = gst_pipeline_get_bus(GST_PIPELINE(pipeline));
	gst_bus_add_watch(bus, bus_call, loop);
	gst_object_unref(bus);

	gst_element_set_state(pipeline, GST_STATE_PLAYING);

	g_main_loop_run(loop);

	gst_element_set_state(pipeline, GST_STATE_NULL);

	gst_object_unref(pipeline);
	g_main_loop_unref(loop);

	return 0;
}

struct VideoGeneratorUserData {
	int direction;
};

struct VideoGeneratorUserData vgud;

static inline uint8_t bounce_u8(int v)
{
	int period = 510;		  /* 255 up + 255 down */
	v %= period;
	if (v < 0) v += period;

	if (v <= 255)
		return (uint8_t)v;
	else
		return (uint8_t)(510 - v);
}

static void example_renderer(
	int pass,
	int frame,
	uint8_t *rgba,
	int width,
	int height,
	int stride,
	void *user_data)
{
	struct VideoGeneratorUserData *ud = user_data;

	int base = frame * ud->direction;

	for (int y = 0; y < height; y++)
	{
		uint8_t *row = rgba + y * stride;

		for (int x = 0; x < width; x++)
		{
			row[x*4+0] = bounce_u8(x + base);
			row[x*4+1] = bounce_u8(y + base);
			row[x*4+2] = bounce_u8(frame * 2 * ud->direction);
			row[x*4+3] = 255;
		}
	}
}

static void example_renderer__(
	int pass,
	int frame,
	uint8_t *rgba,
	int width,
	int height,
	int stride,
	void *user_data)
{
	for (int y = 0; y < height; y++)
	{
		uint8_t *row = rgba + y * stride;

		for (int x = 0; x < width; x++)
		{
			row[x*4+0] = (x + frame) % 256;
			row[x*4+1] = (y + frame) % 256;
			row[x*4+2] = (frame * 2) % 256;
			row[x*4+3] = 255;
		}
	}
}

int main(int argc, char **argv)
{
	gst_init(&argc, &argv);

	printf("Running pass 1\n");
	vgud.direction = 1;
	run_pass(1, example_renderer, &vgud);

	printf("Running pass 2\n");
	vgud.direction = 1;
	run_pass(2, example_renderer, &vgud);

	printf("Encoding finished\n");

	return 0;
}
