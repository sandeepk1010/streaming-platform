#include "config.h"
#include "rtsp_client.h"
#include "pipeline.h"
#include <iostream>

int main(int argc, char* argv[]) {
    AppConfig cfg;
    if (!Config::parse(argc, argv, cfg)) {
        std::cerr << "Failed to parse arguments\n";
        return EXIT_FAILURE;
    }

    Config::print(cfg);

    RTSPClient client(cfg.rtsp_url);
    std::cout << "RTSP endpoint: " << client.url() << "\n";

    Pipeline pipeline(cfg);
    if (!pipeline.setup()) {
        std::cerr << "Pipeline setup failed\n";
        return EXIT_FAILURE;
    }

    bool ok = pipeline.run();
    if (!ok) {
        std::cerr << "Pipeline run failed\n";
        return EXIT_FAILURE;
    }

    std::cout << "Application exited successfully\n";
    return EXIT_SUCCESS;
}
