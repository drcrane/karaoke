#ifndef TTFUTILS_H
#define TTFUTILS_H

#include <ft2build.h>
#include FT_FREETYPE_H
#include <pixman.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
	int width;
	int height;
} ttfutils_textgeometry;

ttfutils_textgeometry ttfutils_calculate_geometry(FT_Library ftLibrary, const char * fontfilename, int font_size, const char * utf8string);
int ttfutils_writeglyphs(const char * fontfilename, FT_Library ftLibrary, int font_size, pixman_image_t * dst_img, int start_x, int start_y, const char * utf8string);
int ttfutils_draw_text(
	FT_Library ft,
	const char *font_file,
	int font_size,
	pixman_image_t *dst,
	int x,
	int y,
	const char *text);
pixman_image_t * render_outlined_glyph_pixman(
    FT_Face face,
    FT_ULong charcode,
    int outline_px,
    float fill_percent
);
pixman_image_t* render_outlined_text_pixman(
    FT_Face face,
    const char *text,
    int outline_px,
    float fill_percentage
);

#ifdef __cplusplus
};
#endif

#endif // TTFUTILS_H

