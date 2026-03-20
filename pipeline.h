#ifndef PIPELINE_H
#define PIPELINE_H

#include "config.h"
#include <gst/gst.h>
#include <gst/app/app.h>
#include <string>
#include <atomic>

class Pipeline {
public:
    explicit Pipeline(const AppConfig& config);
    ~Pipeline();

    bool setup();
    bool run();
    void stop();
    bool is_running() const;

private:
    bool build_pipeline();
    void init_bus_watch();
    void handle_message(GstMessage* message);
    static gboolean bus_call(GstBus* bus, GstMessage* msg, gpointer data);
    static GstFlowReturn on_new_sample(GstElement* sink, gpointer user_data);

    AppConfig _config;
    GstElement* _pipeline;
    GstElement* _source;
    GstElement* _depay;
    GstElement* _decoder;
    GstElement* _conv;
    GstElement* _tee;
    GstElement* _queue_file;
    GstElement* _queue_proc;
    GstElement* _valve;
    GstElement* _encoder;
    GstElement* _parser;
    GstElement* _muxer;
    GstElement* _sink;
    GstElement* _appsink;
    GMainLoop* _loop;
    std::atomic<bool> _running;
    std::atomic<bool> _got_error;
    std::atomic<bool> _motion_detected;
    std::atomic<int> _frame_count;
    std::atomic<bool> _stream_ready;
    guint64 _stream_start_time;
};

#endif // PIPELINE_H
