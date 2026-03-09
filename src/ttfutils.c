#include <stdio.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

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

#include <pixman.h>

#include "ttfutils.h"

#include "utf8.h"
#include "dbg.h"

#define BORDER 4

static uint8_t* copy_bitmap_aligned(const FT_Bitmap *src, int *out_stride) {
	int stride = (src->width + 3) & ~3; // 4-byte aligned
	uint8_t *buf = calloc(stride * src->rows, 1);

	for (int y = 0; y < src->rows; y++)
	{
		memcpy(
			buf + y * stride,
			src->buffer + y * src->pitch,
			src->width
		);
	}

	*out_stride = stride;
	return buf;
}

pixman_image_t* render_outlined_glyph_pixman(FT_Face face, FT_ULong charcode, int outline_px, float fill_percent) {
	FT_Glyph glyph = NULL;
	FT_Glyph strokeGlyph = NULL;
	FT_Stroker stroker = NULL;

	FT_Load_Char(face, charcode, FT_LOAD_DEFAULT /*| FT_LOAD_RENDER*/);
	FT_Get_Glyph(face->glyph, &glyph);

	FT_Stroker_New(face->glyph->library, &stroker);

	FT_Stroker_Set(
		stroker,
		outline_px * 64,
		FT_STROKER_LINECAP_ROUND,
		FT_STROKER_LINEJOIN_ROUND,
		0
	);

	FT_Glyph_Copy(glyph, &strokeGlyph);
	FT_Glyph_StrokeBorder(&strokeGlyph, stroker, 0, 1);

	if (strokeGlyph->format != FT_GLYPH_FORMAT_BITMAP) {
		debug("converting strokeGlyph");
		FT_Glyph_To_Bitmap(&strokeGlyph, FT_RENDER_MODE_NORMAL, NULL, 1);
	}
	FT_Glyph bmpGlyph = glyph;
	if (glyph->format != FT_GLYPH_FORMAT_BITMAP) {
		FT_Error error = FT_Glyph_To_Bitmap(&bmpGlyph, FT_RENDER_MODE_NORMAL, NULL, 1);
		debug("FT_Glyph_To_Bitmap error = %s", FT_Error_String(error));
	}

	debug("bmpGlyph == glyph %d", (bmpGlyph == glyph));

	FT_BitmapGlyph strokeBmp = (FT_BitmapGlyph)strokeGlyph;
	FT_BitmapGlyph fillBmp = (FT_BitmapGlyph)bmpGlyph;

	FT_Bitmap *sb = &strokeBmp->bitmap;
	FT_Bitmap *fb = &fillBmp->bitmap;

	int width  = sb->width;
	int height = sb->rows;

	pixman_image_t *dest =
		pixman_image_create_bits(
			PIXMAN_a8r8g8b8,
			width,
			height,
			NULL,
			width * 4
		);

	int outline_stride;
	uint8_t * outline_buf =
		copy_bitmap_aligned(sb, &outline_stride);

	debug("outline_stride = %d", outline_stride);

	pixman_image_t * outline_mask =
		pixman_image_create_bits(
			PIXMAN_a8,
			sb->width,
			sb->rows,
			(uint32_t *)outline_buf,
			outline_stride
		);

	pixman_color_t outline = {0xffff, 0x0, 0, 0x0};

	pixman_image_t * outline_color =
		pixman_image_create_solid_fill(&outline);

	pixman_image_composite32(
		PIXMAN_OP_OVER,
		outline_color,
		outline_mask,
		dest,
		0,0,
		0,0,
		0,0,
		sb->width, sb->rows
	);

	int fill_stride;
	uint8_t * fill_buf =
		copy_bitmap_aligned(fb, &fill_stride);

	debug("fill_stride = %d", fill_stride);

	pixman_image_t *fill_mask =
		pixman_image_create_bits(
			PIXMAN_a8,
			fb->width,
			fb->rows,
			(uint32_t*)fill_buf,
			fill_stride
		);

	pixman_color_t fill = {0xffff, 0xffff, 0xffff, 0xffff};

	pixman_image_t *fill_color =
		pixman_image_create_solid_fill(&fill);

	pixman_image_composite32(
		PIXMAN_OP_OVER,
		fill_color,
		fill_mask,
		dest,
		0,0,
		0,0,
		fillBmp->left - strokeBmp->left,
		strokeBmp->top - fillBmp->top,
		fb->width,
		fb->rows
	);

	pixman_image_unref(outline_color);
	pixman_image_unref(outline_mask);
	pixman_image_unref(fill_color);
	pixman_image_unref(fill_mask);

	free(outline_buf);
	free(fill_buf);

	FT_Stroker_Done(stroker);
	FT_Done_Glyph(strokeGlyph);
	FT_Done_Glyph(glyph);

	return dest;
}

pixman_image_t* render_outlined_text_pixman(FT_Face face, const char *text, int outline_px, float fill_percentage) {
	FT_Stroker stroker;
	FT_Stroker_New(face->glyph->library, &stroker);
	FT_Stroker_Set(
		stroker,
		outline_px * 64,
		FT_STROKER_LINECAP_ROUND,
		FT_STROKER_LINEJOIN_ROUND,
		0
	);

	// calculate total width and height
	int pen_x = 0, max_above = 0, max_below = 0;
	FT_UInt prev_glyph = 0;
	size_t offs = 0;

	while (text[offs])
	{
		FT_ULong charcode = utf8_decode(text, &offs);

		if (FT_Load_Char(face, charcode, FT_LOAD_DEFAULT))
			continue;

		if (prev_glyph)
		{
			FT_Vector delta;
			FT_Get_Kerning(face, prev_glyph, face->glyph->glyph_index, FT_KERNING_DEFAULT, &delta);
			pen_x += delta.x >> 6;
		}

		FT_Glyph glyph = NULL;
		FT_Get_Glyph(face->glyph, &glyph);
		FT_Glyph_To_Bitmap(&glyph, FT_RENDER_MODE_NORMAL, 0, 1);
		FT_BitmapGlyph bmp_glyph = (FT_BitmapGlyph)glyph;

		int above = bmp_glyph->top;
		int below = bmp_glyph->bitmap.rows - bmp_glyph->top;
		if (above > max_above) max_above = above;
		if (below > max_below) max_below = below;

		pen_x += face->glyph->advance.x >> 6;

		FT_Done_Glyph(glyph);
		prev_glyph = face->glyph->glyph_index;
	}

	int total_width  = pen_x + 2 * BORDER;
	int total_height = max_above + max_below + 2 * BORDER;

	// Create final pixman image
	pixman_image_t *dest =
		pixman_image_create_bits(
			PIXMAN_a8r8g8b8,
			total_width,
			total_height,
			NULL,
			total_width * 4
		);

	pen_x = BORDER;
	prev_glyph = 0;
	offs = 0;

	while (text[offs])
	{
		FT_ULong charcode = utf8_decode(text, &offs);

		if (FT_Load_Char(face, charcode, FT_LOAD_DEFAULT))
			continue;

		if (prev_glyph)
		{
			FT_Vector delta;
			FT_Get_Kerning(face, prev_glyph, face->glyph->glyph_index, FT_KERNING_DEFAULT, &delta);
			pen_x += delta.x >> 6;
		}

		FT_Glyph glyph = NULL;
		FT_Get_Glyph(face->glyph, &glyph);

		// Outline
		FT_Glyph strokeGlyph;
		FT_Glyph_Copy(glyph, &strokeGlyph);
		FT_Glyph_StrokeBorder(&strokeGlyph, stroker, 0, 1);

		FT_Glyph_To_Bitmap(&strokeGlyph, FT_RENDER_MODE_NORMAL, 0, 1);
		FT_Glyph_To_Bitmap(&glyph, FT_RENDER_MODE_NORMAL, 0, 1);

		FT_BitmapGlyph strokeBmp = (FT_BitmapGlyph)strokeGlyph;
		FT_BitmapGlyph fillBmp = (FT_BitmapGlyph)glyph;

		// Outline
		int outline_stride;
		uint8_t *outline_buf = copy_bitmap_aligned(&strokeBmp->bitmap, &outline_stride);
		pixman_image_t *outline_mask =
			pixman_image_create_bits(
				PIXMAN_a8,
				strokeBmp->bitmap.width,
				strokeBmp->bitmap.rows,
				(uint32_t*)outline_buf,
				outline_stride
			);
		pixman_color_t outline_color_val = {0xffff,0,0,0};
		pixman_image_t *outline_color = pixman_image_create_solid_fill(&outline_color_val);

		int outline_x = pen_x + strokeBmp->left;
		int outline_y = BORDER + max_above - strokeBmp->top;

		pixman_image_composite32(
			PIXMAN_OP_OVER,
			outline_color,
			outline_mask,
			dest,
			0,0,0,0,
			outline_x, outline_y,
			strokeBmp->bitmap.width,
			strokeBmp->bitmap.rows
		);

		int fill_stride;
		uint8_t *fill_buf = copy_bitmap_aligned(&fillBmp->bitmap, &fill_stride);
		pixman_image_t *fill_mask =
			pixman_image_create_bits(
				PIXMAN_a8,
				fillBmp->bitmap.width,
				fillBmp->bitmap.rows,
				(uint32_t*)fill_buf,
				fill_stride
			);
		pixman_color_t fill_color_val = {0xffff,0xffff,0xffff,0xffff};
		pixman_image_t *fill_color = pixman_image_create_solid_fill(&fill_color_val);

		int fill_x = pen_x + fillBmp->left;
		int fill_y = BORDER + max_above - fillBmp->top;

		pixman_image_composite32(
			PIXMAN_OP_OVER,
			fill_color,
			fill_mask,
			dest,
			0,0,0,0,
			fill_x, fill_y,
			fillBmp->bitmap.width,
			fillBmp->bitmap.rows
		);

		pen_x += face->glyph->advance.x >> 6;

		pixman_image_unref(outline_color);
		pixman_image_unref(outline_mask);
		pixman_image_unref(fill_color);
		pixman_image_unref(fill_mask);
		free(outline_buf);
		free(fill_buf);
		FT_Done_Glyph(strokeGlyph);
		FT_Done_Glyph(glyph);

		prev_glyph = face->glyph->glyph_index;
	}

	FT_Stroker_Done(stroker);
	return dest;
}
