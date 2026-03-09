#include "videofe.h"
#include <stdio.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_BITMAP_H
#include FT_DRIVER_H
#include FT_MODULE_H
// for FT_Outline_Embolden
#include FT_IMAGE_H
#include FT_OUTLINE_H
#include FT_GLYPH_H
#include FT_STROKER_H

#include "ttfutils.h"
#include "subtitle.h"
#include <pixman.h>
#include "lodepng.h"
#include "dbg.h"

FT_Library ftLibrary = NULL;

struct current_subtitle {
	uint64_t starting_ms;
	uint64_t ending_ms;
	pixman_image_t * image;
};

static void renderer(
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

	//ttfutils_draw_text(ftLibrary, argv[3], 32, png_img, 8, 8, argv[4]);
	//ttfutils_textgeometry tg = ttfutils_calculate_geometry(ftLibrary, argv[3], 32, argv[4]);
}

/* lodepng_decode32 should always decode into RGBA (see implementation */
unsigned char * decodeTwoSteps(const char * filename, unsigned int * const _width, unsigned int * const _height) {
	unsigned error;
	unsigned char * image;
	unsigned width, height;
	unsigned char * png = 0;
	size_t pngsize;
	
	error = lodepng_load_file(&png, &pngsize, filename);
	if (!error) error = lodepng_decode32(&image, &width, &height, png, pngsize);
	if (error) fprintf(stderr, "error %u: %s\n", error, lodepng_error_text(error));
	
	free(png);
	
	if (error) {
	    return NULL;
	}
	
	debug("pngsize = %d width = %d height = %d", (int)pngsize, (int)width, (int)height);
	
	*_width = width;
	*_height = height;
	return image;
}

void encodeTwoSteps(const char * filename, const unsigned char * image, unsigned width, unsigned height) {
	unsigned char * png = NULL;
	size_t pngsize = 0;
	
	unsigned error = lodepng_encode32(&png, &pngsize, image, width, height);
	if (!error) lodepng_save_file(png, pngsize, filename);
	
	if (error) fprintf(stderr, "error %u: %s\n", error, lodepng_error_text(error));
	
	free(png);
}

int main(int argc, char **argv)
{
	int image_width = 1280;
	int image_height = 720;
	void * image_data = malloc(image_width * image_height * 4);
	memset(image_data, 0, image_width * image_height * 4);

	pixman_image_t * png_img = pixman_image_create_bits_no_clear(
			PIXMAN_r8g8b8a8,
			image_width,
			image_height,
			(uint32_t *)image_data,
			image_width * 4);

    auto subs = Subtitle::readVTT("data/threelittlebirds.vtt");

	ftLibrary = NULL;
	FT_Init_FreeType(&ftLibrary);
	FT_Face ftFace = NULL;
	FT_Error error;
	const char * font_filename = "data/Slate-Medium.ttf";
	int font_size = 64;
	size_t utf8string_pos = 0;
	error = FT_New_Face(ftLibrary, font_filename, 0, &ftFace);
	if (error != 0) {
		// Failed to load font
		debug("Failed to load font %s (%s)", FT_Error_String(error), font_filename);
		return 1;
	}
	error = FT_Set_Char_Size(ftFace, 0, (int)(font_size*64), 72, 72);
	if (error != 0) {
		FT_Done_Face(ftFace);
		debug("failed to set size");
		return 1;
	}
	pixman_image_t * outlined_text = render_outlined_text_pixman(ftFace, "Three Little Birds", 4, 0.25);
	int dst_x = (pixman_image_get_width(png_img) / 2) - (pixman_image_get_width(outlined_text) / 2);
	int dst_y = (pixman_image_get_height(png_img) - pixman_image_get_height(outlined_text));
	pixman_image_composite32(
			PIXMAN_OP_OVER,
			outlined_text,
			NULL,
			png_img,
			0,0,  // src x,y
			0,0,  // mask x,y
			dst_x, dst_y,  // dst x,y
			pixman_image_get_width(outlined_text),
			pixman_image_get_height(outlined_text));
	pixman_image_unref(outlined_text);
	pixman_image_unref(png_img);

	encodeTwoSteps("output.png", (const unsigned char *)image_data, image_width, image_height);
	FT_Done_Face(ftFace);
	FT_Done_FreeType(ftLibrary);
	free(image_data);
	/*
	videofe_init(&argc, &argv);

	videofe_context *ctx =
		videofe_context_create(1280, 720, 25, 180);
	FT_Init_FreeType(&ftLibrary);

	printf("Running pass 1\n");
	videofe_run_pass(ctx, 1, renderer, NULL);

	printf("Running pass 2\n");
	videofe_run_pass(ctx, 2, renderer, NULL);

	videofe_context_destroy(ctx);

	printf("Encoding finished\n");
	*/
}
