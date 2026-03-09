#include <stdio.h>
#include <stdlib.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_GLYPH_H

/*
gcc appsrc/miniftbitmap.c -o miniftbitmap `pkgconf --cflags --libs freetype2`
*/

int main(void) {
	FT_Library library;
	FT_Face face;
	FT_Error error;

	if ((error = FT_Init_FreeType(&library))) {
		fprintf(stderr, "Error initializing FreeType: %d\n", error);
		return 1;
	}

	if ((error = FT_New_Face(library, "data/Slate-Medium.ttf", 0, &face))) {
	//if ((error = FT_New_Face(library, "data/verdana.ttf", 0, &face))) {
		fprintf(stderr, "Error loading font: %d\n", error);
		FT_Done_FreeType(library);
		return 1;
	}

	FT_Set_Pixel_Sizes(face, 0, 48);

	if ((error = FT_Load_Char(face, 'A', FT_LOAD_DEFAULT))) {
		fprintf(stderr, "Error loading char: %d\n", error);
		FT_Done_Face(face);
		FT_Done_FreeType(library);
		return 1;
	}

	FT_Glyph glyph;
	if ((error = FT_Get_Glyph(face->glyph, &glyph))) {
		fprintf(stderr, "Error getting glyph: %d\n", error);
		FT_Done_Face(face);
		FT_Done_FreeType(library);
		return 1;
	}

	if ((error = FT_Glyph_To_Bitmap(&glyph, FT_RENDER_MODE_NORMAL, 0, 1))) {
		fprintf(stderr, "Error converting glyph to bitmap: %d\n", error);
		FT_Done_Glyph(glyph);
		FT_Done_Face(face);
		FT_Done_FreeType(library);
		return 1;
	}

	FT_BitmapGlyph bitmap_glyph = (FT_BitmapGlyph)glyph;
	FT_Bitmap* bitmap = &bitmap_glyph->bitmap;

	printf("Bitmap width: %d, rows: %d, pitch: %d\n",
		   bitmap->width, bitmap->rows, bitmap->pitch);

	for (int y = 0; y < bitmap->rows; y++) {
		for (int x = 0; x < bitmap->width; x++) {
			unsigned char pixel = bitmap->buffer[y * bitmap->pitch + x];
			putchar(pixel ? '#' : ' ');
		}
		putchar('\n');
	}

	FT_Done_Glyph(glyph);
	FT_Done_Face(face);
	FT_Done_FreeType(library);

	return 0;
}
