#ifndef UTF8_H
#define UTF8_H

#include <stddef.h>

#define UTF8_MAXLEN 6
#define UTF8_LENGTH(ch) ((unsigned char)ch >= 0xFC ? 6 : \
	((unsigned char)ch >= 0xF8 ? 5 : \
	((unsigned char)ch >= 0xF0 ? 4 : \
	((unsigned char)ch >= 0xE0 ? 3 : \
	((unsigned char)ch >= 0xC0 ? 2 : 1)))))
#define UTF8_ISCONT(ch) ((unsigned char)ch >= 0x80 && \
	(unsigned char)ch <= 0xBF)

/* decode a single character from a UTF-8 string and increment pos by
 * the number of bytes used by that character. pos may be NULL if the
 * number of bytes used is not required */
int utf8_decode(const char * s, size_t * offs);
int utf8_encode(int value, unsigned char * output);

#endif // UTF8_H
