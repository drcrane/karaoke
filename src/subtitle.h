#ifndef SUBTITLE_H
#define SUBTITLE_H

#include <string>
#include <vector>

struct Subtitle {
    std::string text;
    long long start_ms;
    long long end_ms;

    static std::vector<Subtitle> readVTT(const std::string& filename);

private:
    static long long timeToMilliseconds(const char* t);
};

#endif
