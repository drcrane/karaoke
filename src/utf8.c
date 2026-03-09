#include "utf8.h"
#include <stddef.h>

#define ARRAY_SIZE(x) (sizeof(x) / sizeof((x)[0]))

int utf8_encode(int value, unsigned char * output) {
	if (value < 0x80) {
		// 1-byte UTF-8 (ASCII)
		output[0] = value;
		return 1;
	} else if (value < 0x800) {
		// 2-byte UTF-8
		output[0] = 0xC0 | (value >> 6);
		output[1] = 0x80 | (value & 0x3F);
		return 2;
	} else if (value < 0x10000) {
		// 3-byte UTF-8
		output[0] = 0xE0 | (value >> 12);
		output[1] = 0x80 | ((value >> 6) & 0x3F);
		output[2] = 0x80 | (value & 0x3F);
		return 3;
	} else if (value < 0x110000) {
		// 4-byte UTF-8
		output[0] = 0xF0 | (value >> 18);
		output[1] = 0x80 | ((value >> 12) & 0x3F);
		output[2] = 0x80 | ((value >> 6) & 0x3F);
		output[3] = 0x80 | (value & 0x3F);
		return 4;
	} else {
		// Invalid Unicode code point
		return -1;
	}
}

int utf8_decode(const char * s, size_t * offs) {
	int val;
	size_t len;

	if (offs) {
		s += *offs;
	}

	if (UTF8_ISCONT(*s)) {
		return -1;
	}

	len = UTF8_LENGTH(*s);
	switch (len) {
	case 1:
		val = s[0];
		break;
	case 2:
		val = (s[1] & 0x3f) | (s[0] & 0x1f) << 6;
		break;
	case 3:
		val = ((s[2] & 0x3f) | (s[1] & 0x3f) << 6) |
			(s[0] & 0x0f) << 12;
		break;
	case 4:
		val = (((s[3] & 0x3f) | (s[2] & 0x3f) << 6) |
			(s[1] & 0x3f) << 12) | (s[0] & 0x3f) << 18;
		break;
	case 5:
		val = ((((s[4] & 0x3f) | (s[3] & 0x3f) << 6) |
			(s[2] & 0x3f) << 12) | (s[1] & 0x3f) << 18) |
			(s[0] & 0x3f) << 24;
		break;
	case 6:
		val = (((((s[5] & 0x3f) | (s[4] & 0x3f) << 6) |
			(s[3] & 0x3f) << 12) | (s[2] & 0x3f) << 18) |
			(s[1] & 0x3f) << 24) | (s[0] & 0x3f) << 30;
		break;
	default:
		return -1;
	}
	if (offs) {
		*offs += len;
	}
	return val;
}

