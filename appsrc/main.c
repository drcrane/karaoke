#include <stdint.h>
#include <string.h>
#include <gst/gst.h>
#include <gst/app/gstappsrc.h>

#define WIDTH 1280
#define HEIGHT 720
#define FPS_NUM 25
#define FPS_DEN 1

typedef struct {
    GstElement *pipeline;
    GstElement *appsrc;
    GstElement *videoconvert;
    GstElement *encoder;
    GstElement *parser;
    GstElement *muxer;
    GstElement *sink;
    GstBus *bus;
    guint pass;
    gchar *stats_file;
} EncoderContext;

static EncoderContext *
encoder_context_new(const char *output_filename,
                    const char *stats_file)
{
    EncoderContext *ctx = g_new0(EncoderContext, 1);
    ctx->stats_file = g_strdup(stats_file);

    gst_init(NULL, NULL);

    ctx->pipeline      = gst_pipeline_new("encoder-pipeline");
    ctx->appsrc        = gst_element_factory_make("appsrc", "source");
    ctx->videoconvert  = gst_element_factory_make("videoconvert", "convert");
    ctx->encoder       = gst_element_factory_make("x264enc", "x264");
    ctx->parser        = gst_element_factory_make("h264parse", "parser");
    ctx->muxer         = gst_element_factory_make("mp4mux", "mux");
    ctx->sink          = gst_element_factory_make("filesink", "sink");

    if (!ctx->pipeline || !ctx->appsrc || !ctx->videoconvert ||
        !ctx->encoder || !ctx->parser || !ctx->muxer || !ctx->sink) {
        g_printerr("Failed to create GStreamer elements\n");
        return NULL;
    }

    /* appsrc caps: RGBA input */
    GstCaps *caps = gst_caps_new_simple(
        "video/x-raw",
        "format", G_TYPE_STRING, "RGBA",
        "width", G_TYPE_INT, WIDTH,
        "height", G_TYPE_INT, HEIGHT,
        "framerate", GST_TYPE_FRACTION, FPS_NUM, FPS_DEN,
        NULL);

    g_object_set(ctx->appsrc,
        "caps", caps,
        "format", GST_FORMAT_TIME,
        "is-live", FALSE,
        "do-timestamp", FALSE,
        NULL);

    gst_caps_unref(caps);

    g_object_set(ctx->sink,
        "location", output_filename,
        NULL);

    gst_bin_add_many(GST_BIN(ctx->pipeline),
        ctx->appsrc,
        ctx->videoconvert,
        ctx->encoder,
        ctx->parser,
        ctx->muxer,
        ctx->sink,
        NULL);

    if (!gst_element_link_many(ctx->appsrc,
                              ctx->videoconvert,
                              ctx->encoder,
                              ctx->parser,
                              ctx->muxer,
                              ctx->sink,
                              NULL)) {
        g_printerr("Failed to link pipeline\n");
        return NULL;
    }

    ctx->bus = gst_element_get_bus(ctx->pipeline);
    return ctx;
}

static gboolean
wait_for_eos(EncoderContext *ctx)
{
    while (1) {
        GstMessage *msg = gst_bus_timed_pop_filtered(
            ctx->bus,
            GST_CLOCK_TIME_NONE,
            GST_MESSAGE_EOS | GST_MESSAGE_ERROR);

        if (!msg)
            continue;

        if (GST_MESSAGE_TYPE(msg) == GST_MESSAGE_ERROR) {
            GError *err;
            gchar *dbg;
            gst_message_parse_error(msg, &err, &dbg);
            g_printerr("Error: %s\n", err->message);
            g_error_free(err);
            g_free(dbg);
            gst_message_unref(msg);
            return FALSE;
        }

        gst_message_unref(msg);
        return TRUE;
    }
}

void encoder_context_start_pass(EncoderContext *ctx, guint pass)
{
    if (pass == 1)
		pass = 17;
    else if (pass == 2)
        pass = 18;
    else
        pass = 4; // quant

    gst_element_set_state(ctx->pipeline, GST_STATE_NULL);

    g_object_set(ctx->encoder,
        "pass", pass,
        "multipass-cache-file", ctx->stats_file,
        "bitrate", 4000,          /* kbps */
        "key-int-max", FPS_NUM*2,
        "speed-preset", 4,
        NULL);

    gst_element_set_state(ctx->pipeline, GST_STATE_PLAYING);
}

void
encoder_context_end_pass(EncoderContext *ctx)
{
    gst_app_src_end_of_stream(GST_APP_SRC(ctx->appsrc));
    wait_for_eos(ctx);
}

void
encoder_context_free(EncoderContext *ctx)
{
    if (!ctx)
        return;

    gst_object_unref(ctx->bus);
    gst_object_unref(ctx->pipeline);
    g_free(ctx->stats_file);
    g_free(ctx);
}

void
encode_frame(EncoderContext *ctx,
             const uint8_t *rgba_frame,
             guint64 pts_ns)
{
    GstBuffer *buffer =
        gst_buffer_new_allocate(NULL, WIDTH * HEIGHT * 4, NULL);

    GstMapInfo map;
    gst_buffer_map(buffer, &map, GST_MAP_WRITE);
    memcpy(map.data, rgba_frame, WIDTH * HEIGHT * 4);
    gst_buffer_unmap(buffer, &map);

    GST_BUFFER_PTS(buffer) = pts_ns;
    GST_BUFFER_DURATION(buffer) =
        gst_util_uint64_scale_int(1, GST_SECOND, FPS_NUM);

    gst_app_src_push_buffer(GST_APP_SRC(ctx->appsrc), buffer);
}

int
main(int argc, char *argv[])
{
    const char *out_file   = "output.mp4";
    const char *statsfile  = "my_x264.stats";

    EncoderContext *ctx = encoder_context_new(out_file, statsfile);
    if (!ctx)
        return -1;

    uint8_t *frame = g_malloc0(WIDTH * HEIGHT * 4);

    /* -------- Pass 1 -------- */
    encoder_context_start_pass(ctx, 1);
    for (guint i = 0; i < 250; i++) {
        guint64 pts = i * (GST_SECOND / FPS_NUM);
        encode_frame(ctx, frame, pts);
    }
    encoder_context_end_pass(ctx);

    /* -------- Pass 2 -------- */
    encoder_context_start_pass(ctx, 2);
    for (guint i = 0; i < 250; i++) {
        guint64 pts = i * (GST_SECOND / FPS_NUM);
        encode_frame(ctx, frame, pts);
    }
    encoder_context_end_pass(ctx);

    g_free(frame);
    encoder_context_free(ctx);
    return 0;
}

