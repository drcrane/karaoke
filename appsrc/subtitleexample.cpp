#include "subtitle.h"
#include <iostream>

int main(int argc, char *argv[]) {
	auto subs = Subtitle::readVTT(argv[1]);

	for (const auto& s : subs) {
		std::cout << s.start_ms << " -> " << s.end_ms << "\n";
		std::cout << s.text << "\n\n";
	}
}
