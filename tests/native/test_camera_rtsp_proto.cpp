#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "../../chatgpt/src/camera_rtsp_proto.h"

TEST_CASE("RTSP request line and headers") {
    char method[16], uri[128];
    CHECK(camRtspParseRequestLine("DESCRIBE rtsp://192.168.1.10:554/stream RTSP/1.0\r\n", method, sizeof(method), uri, sizeof(uri)));
    CHECK(doctest::String(method) == "DESCRIBE");
    CHECK(doctest::String(uri) == "rtsp://192.168.1.10:554/stream");
    CHECK_FALSE(camRtspParseRequestLine("", method, sizeof(method), uri, sizeof(uri)));

    const char* req = "SETUP rtsp://ip/stream/trackID=0 RTSP/1.0\r\nCSeq: 7\r\nTransport: RTP/AVP/TCP;unicast;interleaved=0-1\r\nSession: 1234\r\n\r\n";
    char val[128];
    CHECK(camRtspFindHeader(req, "cseq", val, sizeof(val)));
    CHECK(doctest::String(val) == "7");
    CHECK(camRtspFindHeader(req, "Transport", val, sizeof(val)));
    CHECK(strstr(val, "interleaved=0-1") != nullptr);
    CHECK(camRtspFindHeader(req, "Session", val, sizeof(val)));
    CHECK(doctest::String(val) == "1234");
    CHECK_FALSE(camRtspFindHeader(req, "Authorization", val, sizeof(val)));
}

TEST_CASE("RTSP transport parsing") {
    bool tcp = false;
    uint8_t ir = 9, it = 9;
    uint16_t cr = 0, ct = 0;
    CHECK(camRtspParseTransport("RTP/AVP/TCP;unicast;interleaved=2-3", &tcp, &ir, &it, &cr, &ct));
    CHECK(tcp);
    CHECK(ir == 2);
    CHECK(it == 3);

    CHECK(camRtspParseTransport("RTP/AVP;unicast;client_port=5000-5001", &tcp, &ir, &it, &cr, &ct));
    CHECK_FALSE(tcp);
    CHECK(cr == 5000);
    CHECK(ct == 5001);

    CHECK(camRtspParseTransport("RTP/AVP;unicast;client_port=6000", &tcp, &ir, &it, &cr, &ct));
    CHECK(cr == 6000);
    CHECK(ct == 6001);

    CHECK_FALSE(camRtspParseTransport("RTP/AVP;multicast", &tcp, &ir, &it, &cr, &ct));
    CHECK_FALSE(camRtspParseTransport("garbage", &tcp, &ir, &it, &cr, &ct));
}

TEST_CASE("RTSP SDP advertises JPEG payload type 26") {
    char sdp[384];
    size_t n = camRtspBuildSdp(sdp, sizeof(sdp), 1280, 720, 15);
    CHECK(n > 0);
    CHECK(strstr(sdp, "m=video 0 RTP/AVP 26") != nullptr);
    CHECK(strstr(sdp, "a=rtpmap:26 JPEG/90000") != nullptr);
    CHECK(strstr(sdp, "a=framerate:15") != nullptr);
    CHECK(strstr(sdp, "a=control:trackID=0") != nullptr);
    CHECK(camRtspBuildSdp(sdp, 10, 640, 480, 15) == 0);
}

TEST_CASE("RTP JPEG packetization fragments with marker on last") {
    uint8_t frame[3000];
    for (size_t i = 0; i < sizeof(frame); i++) frame[i] = (uint8_t)(i & 0xFF);
    uint8_t out[1500];
    size_t maxPayload = 1380;

    size_t n1 = camRtspBuildRtpJpegPacket(out, sizeof(out), frame, sizeof(frame), 0,
                                          maxPayload, 1280, 720, 100, 90000, 0x12345678, false);
    CHECK(n1 == 20 + maxPayload);
    CHECK(out[0] == 0x80);
    CHECK(out[1] == 26);                 // marker clear
    CHECK(out[2] == 0);
    CHECK(out[3] == 100); // seq
    CHECK(out[7] == 0x90);               // 90000 >> 8
    CHECK(out[12] == 0);
    CHECK(out[13] == 0);
    CHECK(out[14] == 0);
    CHECK(out[15] == 0); // offset 0
    CHECK(out[16] == 1);                 // 4:2:0
    CHECK(out[18] == 160);               // 1280/8
    CHECK(out[19] == 90);                // 720/8
    CHECK(memcmp(out + 20, frame, maxPayload) == 0);

    size_t off = maxPayload;
    size_t n2 = camRtspBuildRtpJpegPacket(out, sizeof(out), frame, sizeof(frame), off,
                                          maxPayload, 1280, 720, 101, 90000, 0x12345678, false);
    CHECK(n2 == 20 + maxPayload);
    CHECK(out[13] == (uint8_t)((off >> 16) & 0xFF));
    CHECK(out[14] == (uint8_t)((off >> 8) & 0xFF));
    CHECK(out[15] == (uint8_t)(off & 0xFF));
    CHECK(memcmp(out + 20, frame + off, maxPayload) == 0);

    off += maxPayload;
    size_t n3 = camRtspBuildRtpJpegPacket(out, sizeof(out), frame, sizeof(frame), off,
                                          maxPayload, 1280, 720, 102, 90000, 0x12345678, true);
    CHECK(n3 == 20 + (sizeof(frame) - off));
    CHECK(out[1] == (26 | 0x80));        // marker set
    CHECK(camRtspBuildRtpJpegPacket(out, sizeof(out), frame, sizeof(frame), sizeof(frame),
                                    maxPayload, 1280, 720, 103, 90000, 0x12345678, true) == 0);
}

TEST_CASE("SRT timestamp, cue and telemetry line") {
    char t[16];
    CHECK(camSrtFormatTime(0, t, sizeof(t)) > 0);
    CHECK(doctest::String(t) == "00:00:00,000");
    CHECK(camSrtFormatTime(3723004UL, t, sizeof(t)) > 0);
    CHECK(doctest::String(t) == "01:02:03,004");

    char entry[256];
    CHECK(camSrtBuildEntry(entry, sizeof(entry), 5, 1000, 2000, "cam 1280x720") > 0);
    CHECK(strstr(entry, "5\r\n00:00:01,000 --> 00:00:02,000\r\ncam 1280x720\r\n\r\n") != nullptr);

    char line[96];
    CHECK(camSrtBuildTelemetryLine(line, sizeof(line), true, 2026, 12, 19, 14, 5, 6,
                                   1280, 720, 15, 42) > 0);
    CHECK(doctest::String(line) == "2026-12-19 14:05:06 cam 1280x720 15fps #42");
    CHECK(camSrtBuildTelemetryLine(line, sizeof(line), false, 0, 0, 0, 0, 0, 0,
                                   640, 480, 10, 7) > 0);
    CHECK(doctest::String(line) == "cam 640x480 10fps #7");
}
