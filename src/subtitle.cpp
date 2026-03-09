#include "subtitle.h"

#include <fstream>
#include <cstring>

static inline int parse2(const char* p) {
	return (p[0] - '0') * 10 + (p[1] - '0');
}

static inline int parse3(const char* p) {
	return (p[0] - '0') * 100 +
		   (p[1] - '0') * 10 +
		   (p[2] - '0');
}

long long Subtitle::timeToMilliseconds(const char* t) {

	const char* first_colon = std::strchr(t, ':');
	const char* second_colon = std::strchr(first_colon + 1, ':');

	int h = 0;
	int m;
	int s;
	int ms;

	if (second_colon) {
		// HH:MM:SS.mmm
		h  = parse2(t);
		m  = parse2(t + 3);
		s  = parse2(t + 6);
		ms = parse3(t + 9);
	} else {
		// MM:SS.mmm
		m  = parse2(t);
		s  = parse2(t + 3);
		ms = parse3(t + 6);
	}

	return ((h * 3600LL + m * 60LL + s) * 1000LL + ms);
}

static bool startsWith(const char* s, const char* prefix) {
	return std::strncmp(s, prefix, std::strlen(prefix)) == 0;
}

std::vector<Subtitle> Subtitle::readVTT(const std::string& filename) {

	std::ifstream file(filename, std::ios::binary);
	std::vector<Subtitle> subs;

	if (!file)
		return subs;

	std::string line;

	// --- Handle UTF-8 BOM ---
	std::getline(file, line);
	if (line.size() >= 3 &&
		(unsigned char)line[0] == 0xEF &&
		(unsigned char)line[1] == 0xBB &&
		(unsigned char)line[2] == 0xBF) {
		line.erase(0, 3);
	}

	// Skip WEBVTT header if present
	if (line != "WEBVTT") {
		file.seekg(0);
	}

	while (std::getline(file, line)) {

		if (line.empty())
			continue;

		const char* p = line.c_str();

		// --- Skip NOTE / STYLE / REGION blocks ---
		if (startsWith(p, "NOTE") ||
			startsWith(p, "STYLE") ||
			startsWith(p, "REGION")) {

			while (std::getline(file, line) && !line.empty());
			continue;
		}

		const char* arrow = std::strstr(p, "-->");
		if (!arrow)
			continue;

		Subtitle sub;

		sub.start_ms = timeToMilliseconds(p);

		const char* end = arrow + 3;
		while (*end == ' ' || *end == '>')
			++end;

		sub.end_ms = timeToMilliseconds(end);

		std::string text;

		while (std::getline(file, line) && !line.empty()) {

			if (!text.empty())
				text += '\n';

			text += line;
		}

		sub.text = std::move(text);
		subs.push_back(std::move(sub));
	}

	return subs;
}
