#ifndef CONFIG_H
#define CONFIG_H

#include <string>

struct AppConfig {
    std::string rtsp_url;
    std::string output_prefix;
    std::string codec;
    int bitrate;
    int segment_seconds;
    bool enable_record;
    bool use_jetson_hw;
    bool enable_opencv;
    bool enable_motion;
    int verbose;
};

class Config {
public:
    static bool parse(int argc, char* argv[], AppConfig& cfg);
    static void print(const AppConfig& cfg);
};

#endif // CONFIG_H
