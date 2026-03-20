#include "config.h"
#include <iostream>

bool Config::parse(int argc, char* argv[], AppConfig& cfg) {
    cfg.rtsp_url = "";
    cfg.output_prefix = "output";
    cfg.codec = "h264";
    cfg.bitrate = 4000;
    cfg.segment_seconds = 300;
    cfg.enable_record = true;
    cfg.use_jetson_hw = false;
    cfg.enable_opencv = false;
    cfg.enable_motion = false;
    cfg.verbose = 0;

    auto usage = [&]() {
        std::cout << "usage: rtsp_recorder "
                  << "--rtsp <url> [--out <prefix>] [--codec h264|h265] "
                  << "[--bitrate kbps] [--segment-sec n] [--jetson] "
                  << "[--opencv] [--motion] [--no-record] [--verbose]\n";
    };

    if (argc < 3) {
        usage();
        return false;
    }

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--rtsp" && i + 1 < argc) {
            cfg.rtsp_url = argv[++i];
        } else if (arg == "--out" && i + 1 < argc) {
            cfg.output_prefix = argv[++i];
        } else if (arg == "--codec" && i + 1 < argc) {
            cfg.codec = argv[++i];
            if (cfg.codec != "h264" && cfg.codec != "h265") {
                std::cerr << "codec must be h264 or h265\n";
                return false;
            }
        } else if (arg == "--bitrate" && i + 1 < argc) {
            cfg.bitrate = std::stoi(argv[++i]);
        } else if (arg == "--segment-sec" && i + 1 < argc) {
            cfg.segment_seconds = std::stoi(argv[++i]);
        } else if (arg == "--jetson") {
            cfg.use_jetson_hw = true;
        } else if (arg == "--opencv") {
            cfg.enable_opencv = true;
        } else if (arg == "--motion") {
            cfg.enable_motion = true;
        } else if (arg == "--no-record") {
            cfg.enable_record = false;
        } else if (arg == "--verbose") {
            cfg.verbose++;
        } else if (arg == "--help" || arg == "-h") {
            usage();
            return false;
        } else {
            std::cerr << "unknown argument: " << arg << "\n";
            usage();
            return false;
        }
    }

    if (cfg.rtsp_url.empty()) {
        std::cerr << "rtsp URL is required\n";
        usage();
        return false;
    }

    if (cfg.enable_motion && !cfg.enable_opencv) {
        std::cerr << "--motion requires --opencv\n";
        return false;
    }

    return true;
}

void Config::print(const AppConfig& cfg) {
    std::cout << "Configuration:\n";
    std::cout << "  rtsp_url: " << cfg.rtsp_url << "\n";
    std::cout << "  output_prefix: " << cfg.output_prefix << "\n";
    std::cout << "  codec: " << cfg.codec << "\n";
    std::cout << "  bitrate: " << cfg.bitrate << "\n";
    std::cout << "  segment_seconds: " << cfg.segment_seconds << "\n";
    std::cout << "  enable_record: " << (cfg.enable_record ? "yes" : "no") << "\n";
    std::cout << "  use_jetson_hw: " << (cfg.use_jetson_hw ? "yes" : "no") << "\n";
    std::cout << "  enable_opencv: " << (cfg.enable_opencv ? "yes" : "no") << "\n";
    std::cout << "  enable_motion: " << (cfg.enable_motion ? "yes" : "no") << "\n";
    std::cout << "  verbose: " << cfg.verbose << "\n";
}
