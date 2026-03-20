#include "pipeline.h"
#include <iostream>
#include <csignal>

#ifdef USE_OPENCV
#include <opencv2/opencv.hpp>
#endif

static gboolean need_quit = FALSE;
static void handle_sigint(int sig) {
    (void)sig;
    need_quit = TRUE;
}

Pipeline::Pipeline(const AppConfig& config)
    : _config(config), _pipeline(nullptr), _source(nullptr), _depay(nullptr), _decoder(nullptr), _conv(nullptr),
      _tee(nullptr), _queue_file(nullptr), _queue_proc(nullptr), _valve(nullptr), _encoder(nullptr), _parser(nullptr),
      _muxer(nullptr), _sink(nullptr), _appsink(nullptr), _loop(nullptr), _running(false), _got_error(false), _motion_detected(false)
{
    gst_init(nullptr, nullptr);
    signal(SIGINT, handle_sigint);
    signal(SIGTERM, handle_sigint);
}

Pipeline::~Pipeline() {
    stop();
    if (_pipeline) {
        gst_object_unref(_pipeline);
        _pipeline = nullptr;
    }
    if (_loop) {
        g_main_loop_unref(_loop);
        _loop = nullptr;
    }
}

bool Pipeline::setup() {
    return build_pipeline();
}

bool Pipeline::run() {
    if (!_pipeline) {
        std::cerr << "Pipeline not initialized!\n";
        return false;
    }

    _loop = g_main_loop_new(NULL, FALSE);
    _running = true;

    GstStateChangeReturn ret = gst_element_set_state(_pipeline, GST_STATE_PLAYING);
    if (ret == GST_STATE_CHANGE_FAILURE) {
        std::cerr << "Unable to set pipeline to PLAYING state\n";
        _got_error = true;
        return false;
    }

    g_main_loop_run(_loop);

    gst_element_set_state(_pipeline, GST_STATE_NULL);
    _running = false;

    if (_got_error) {
        std::cerr << "Pipeline stopped due to error\n";
        return false;
    }

    std::cout << "Pipeline exited normally\n";
    return true;
}

void Pipeline::stop() {
    if (_pipeline) {
        gst_element_send_event(_pipeline, gst_event_new_eos());
        gst_element_set_state(_pipeline, GST_STATE_NULL);
    }
    if (_loop && g_main_loop_is_running(_loop)) {
        g_main_loop_quit(_loop);
    }
    _running = false;
}

bool Pipeline::is_running() const {
    return _running.load();
}

bool Pipeline::build_pipeline() {
    std::string rtsp_url = _config.rtsp_url;
    _pipeline = gst_pipeline_new("rtsp-record-pipeline");
    if (!_pipeline) {
        std::cerr << "Failed to create pipeline\n";
        return false;
    }

    _source = gst_element_factory_make("rtspsrc", "source");
    if (!_source) { std::cerr << "Failed to create rtspsrc\n"; return false; }
    g_object_set(_source, "location", rtsp_url.c_str(), "latency", 200, "retry-timeout", 2000000, "drop-on-latency", TRUE, NULL);

    const char* depay_name = (_config.codec == "h265") ? "rtph265depay" : "rtph264depay";
    _depay = gst_element_factory_make(depay_name, "depay");
    if (!_depay) { std::cerr << "Failed to create depayloader\n"; return false; }

    _decoder = gst_element_factory_make("decodebin", "decoder");
    if (!_decoder) { std::cerr << "Failed to create decodebin\n"; return false; }

    _conv = gst_element_factory_make("videoconvert", "videoconvert");
    if (!_conv) { std::cerr << "Failed to create videoconvert\n"; return false; }

    _tee = gst_element_factory_make("tee", "tee");
    _queue_file = gst_element_factory_make("queue", "queue_file");
    _queue_proc = gst_element_factory_make("queue", "queue_proc");
    _valve = gst_element_factory_make("valve", "valve");
    if (!_tee || !_queue_file || !_queue_proc || !_valve) {
        std::cerr << "Failed to create tee/queue/valve elements\n";
        return false;
    }
    g_object_set(G_OBJECT(_valve), "drop", _config.enable_motion ? TRUE : FALSE, NULL);

    gst_bin_add_many(GST_BIN(_pipeline), _source, _depay, _decoder, _conv, _tee, _queue_file, _queue_proc, _valve, NULL);

    gst_element_link(_depay, _decoder);

    g_signal_connect(_source, "pad-added", G_CALLBACK(+[](GstElement* src, GstPad* pad, gpointer data) {
        GstElement* depay = static_cast<GstElement*>(data);
        GstPad* sinkpad = gst_element_get_static_pad(depay, "sink");
        if (sinkpad) {
            if (gst_pad_is_linked(sinkpad) == FALSE) {
                gst_pad_link(pad, sinkpad);
            }
            gst_object_unref(sinkpad);
        }
    }), _depay);

    g_signal_connect(_decoder, "pad-added", G_CALLBACK(+[](GstElement* decoder, GstPad* pad, gpointer data) {
        GstElement* conv = static_cast<GstElement*>(data);
        GstPad* sinkpad = gst_element_get_static_pad(conv, "sink");
        if (sinkpad) {
            if (!gst_pad_is_linked(sinkpad)) {
                gst_pad_link(pad, sinkpad);
            }
            gst_object_unref(sinkpad);
        }
    }), _conv);

    if (!gst_element_link(_conv, _tee)) {
        std::cerr << "Failed to link conv -> tee\n";
        return false;
    }

    if (!gst_element_link_many(_tee, _queue_file, _valve, _queue_proc, NULL)) {
        std::cerr << "Failed to link tee+queues+valve\n";
        return false;
    }

    _muxer = gst_element_factory_make("mp4mux", "mp4mux");
    _sink = gst_element_factory_make("splitmuxsink", "splitmuxsink");
    if (!_muxer || !_sink) {
        std::cerr << "Failed to create mp4mux and splitmuxsink\n";
        return false;
    }
    g_object_set(_sink,
                 "location", (_config.output_prefix + "_%05d.mp4").c_str(),
                 "max-size-time", (guint64)_config.segment_seconds * GST_SECOND,
                 "muxer", _muxer,
                 NULL);

    if (_config.use_jetson_hw) {
        GstElement* hwconv = gst_element_factory_make("nvvidconv", "nvvidconv");
        GstElement* hwenc = gst_element_factory_make((_config.codec == "h265") ? "nvv4l2h265enc" : "nvv4l2h264enc", "encoder");
        if (!hwconv || !hwenc) {
            std::cerr << "Failed to create Jetson hw elements\n";
            return false;
        }
        gst_bin_add_many(GST_BIN(_pipeline), hwconv, hwenc, NULL);
        if (!gst_element_link_many(_queue_file, hwconv, _tee, NULL)) {
            std::cerr << "Failed to link file queue -> hwconv -> tee (should be file branch)\n";
            return false;
        }
        gst_bin_add(GST_BIN(_pipeline), _encoder);
        if (!gst_element_link_many(_queue_file, hwenc, _muxer, NULL)) {
            std::cerr << "Failed to link file queue -> hwenc -> muxer\n";
            return false;
        }
    } else {
        _encoder = gst_element_factory_make((_config.codec == "h265") ? "x265enc" : "x264enc", "encoder");
        _parser = gst_element_factory_make((_config.codec == "h265") ? "h265parse" : "h264parse", "parser");
        if (!_encoder || !_parser) {
            std::cerr << "Failed to create software encoder or parser\n";
            return false;
        }

        g_object_set(G_OBJECT(_encoder), "bitrate", _config.bitrate, NULL);

        gst_bin_add_many(GST_BIN(_pipeline), _encoder, _parser, NULL);

        if (!gst_element_link_many(_queue_file, _encoder, _parser, _muxer, NULL)) {
            std::cerr << "Failed to link software path file queue->encoder->parser->muxer\n";
            return false;
        }
    }

    #ifdef USE_OPENCV
    if (_config.enable_opencv) {
        _appsink = gst_element_factory_make("appsink", "appsink");
        if (!_appsink) {
            std::cerr << "Failed to create appsink\n";
            return false;
        }
        g_object_set(_appsink, "emit-signals", TRUE, "sync", FALSE, "max-buffers", 1, "drop", TRUE, NULL);
        gst_bin_add(GST_BIN(_pipeline), _appsink);
        if (!gst_element_link_many(_queue_proc, _appsink, NULL)) {
            std::cerr << "Failed to link proc queue -> appsink\n";
            return false;
        }
        g_signal_connect(_appsink, "new-sample", G_CALLBACK(Pipeline::on_new_sample), this);
    } else
    #endif
    {
        GstElement* fakesink = gst_element_factory_make("fakesink", "fakesink");
        if (!fakesink) {
            std::cerr << "Failed to create fakesink\n";
            return false;
        }
        gst_bin_add(GST_BIN(_pipeline), fakesink);
        if (!gst_element_link_many(_queue_proc, fakesink, NULL)) {
            std::cerr << "Failed to link proc queue -> fakesink\n";
            return false;
        }
    }

    gst_bin_add_many(GST_BIN(_pipeline), _muxer, _sink, NULL);

    init_bus_watch();

    return true;
}

void Pipeline::init_bus_watch() {
    GstBus* bus = gst_pipeline_get_bus(GST_PIPELINE(_pipeline));
    gst_bus_add_watch(bus, Pipeline::bus_call, this);
    gst_object_unref(bus);
}

void Pipeline::handle_message(GstMessage* message) {
    switch (GST_MESSAGE_TYPE(message)) {
        case GST_MESSAGE_ERROR: {
            GError* err = nullptr;
            gchar* debug = nullptr;
            gst_message_parse_error(message, &err, &debug);
            std::cerr << "ERROR: " << (err ? err->message : "unknown") << "\n";
            if (debug) std::cerr << "Debug: " << debug << "\n";
            if (err) g_error_free(err);
            if (debug) g_free(debug);
            _got_error = true;
            if (_loop && g_main_loop_is_running(_loop)) g_main_loop_quit(_loop);
            break;
        }
        case GST_MESSAGE_EOS:
            std::cout << "EOS received\n";
            if (_loop && g_main_loop_is_running(_loop)) g_main_loop_quit(_loop);
            break;
        case GST_MESSAGE_STATE_CHANGED:
            if (GST_MESSAGE_SRC(message) == GST_OBJECT(_pipeline)) {
                GstState oldstate, newstate, pending;
                gst_message_parse_state_changed(message, &oldstate, &newstate, &pending);
                std::cout << "Pipeline state: " << gst_element_state_get_name(oldstate)
                          << " -> " << gst_element_state_get_name(newstate) << "\n";
            }
            break;
        default:
            break;
    }
}

gboolean Pipeline::bus_call(GstBus* bus, GstMessage* msg, gpointer data) {
    Pipeline* self = static_cast<Pipeline*>(data);
    if (!self) return FALSE;
    self->handle_message(msg);

    if (need_quit) {
        std::cout << "SIGINT/TERM received, stopping pipeline\n";
        self->stop();
        return FALSE;
    }
    return TRUE;
}

GstFlowReturn Pipeline::on_new_sample(GstElement* sink, gpointer user_data) {
#ifdef USE_OPENCV
    Pipeline* self = static_cast<Pipeline*>(user_data);
    GstSample* sample = gst_app_sink_pull_sample(GST_APP_SINK(sink));
    if (!sample) return GST_FLOW_ERROR;

    GstBuffer* buffer = gst_sample_get_buffer(sample);
    GstCaps* caps = gst_sample_get_caps(sample);
    GstMapInfo map;
    if (!gst_buffer_map(buffer, &map, GST_MAP_READ)) {
        gst_sample_unref(sample);
        return GST_FLOW_ERROR;
    }

    GstStructure* s = gst_caps_get_structure(caps, 0);
    int width = 0, height = 0;
    gst_structure_get_int(s, "width", &width);
    gst_structure_get_int(s, "height", &height);

    GstVideoInfo vinfo;
    if (!gst_video_info_from_caps(&vinfo, caps)) {
        gst_buffer_unmap(buffer, &map);
        gst_sample_unref(sample);
        return GST_FLOW_ERROR;
    }

    cv::Mat frame(height, width, CV_8UC3, (char*)map.data, cv::Mat::AUTO_STEP);
    cv::Mat gray, blur, diff;
    static cv::Mat prev;
    cv::cvtColor(frame, gray, cv::COLOR_BGR2GRAY);
    cv::GaussianBlur(gray, blur, cv::Size(21, 21), 0);
    bool motion = false;

    if (!prev.empty()) {
        cv::absdiff(prev, blur, diff);
        cv::threshold(diff, diff, 25, 255, cv::THRESH_BINARY);
        double motionAmount = cv::sum(diff)[0] / 255.0;
        double threshold = double(width) * double(height) * 0.01;
        motion = (motionAmount > threshold);
        if (motion) {
            std::cout << "Motion detected: " << motionAmount << " > " << threshold << "\n";
            self->_motion_detected = true;
            g_object_set(self->_valve, "drop", FALSE, NULL);
        } else if (self->_motion_detected) {
            // keep writing while motion lasted; reset after a short period in production
            self->_motion_detected = false;
            if (self->_config.enable_motion) {
                g_object_set(self->_valve, "drop", TRUE, NULL);
                std::cout << "Motion ended; valve closed\n";
            }
        }
    }

    blur.copyTo(prev);
    gst_buffer_unmap(buffer, &map);
    gst_sample_unref(sample);
    return GST_FLOW_OK;
#else
    (void)sink; (void)user_data;
    return GST_FLOW_OK;
#endif
}
