#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "../../chatgpt/src/net_sniffer_capture.h"

#include <vector>

static std::vector<uint8_t> makeIpv4TcpFrame(size_t payloadLen = 0) {
    std::vector<uint8_t> f(14u + 20u + 20u + payloadLen, 0u);
    f[12] = 0x08u;
    f[13] = 0x00u;
    const size_t ip = 14u;
    f[ip] = 0x45u;                       // IPv4, IHL 5 (20 bytes)
    uint16_t totalLen = (uint16_t)(20u + 20u + payloadLen);
    f[ip + 2] = (uint8_t)(totalLen >> 8);
    f[ip + 3] = (uint8_t)(totalLen & 0xFFu);
    f[ip + 9] = 6u;                      // TCP
    const size_t tcp = ip + 20u;
    f[tcp + 12] = 0x50u;                 // data offset 5 (20 bytes)
    for (size_t i = 0; i < payloadLen; ++i) {
        f[14u + 20u + 20u + i] = (uint8_t)(0xA0u + i);
    }
    return f;
}

static bool sameBytes(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

TEST_CASE("IPv4/TCP filter accepts IPv4/TCP, trims Ethernet padding, rejects others") {
    std::vector<uint8_t> frame = makeIpv4TcpFrame(10);
    size_t outLen = 0;
    CHECK(netSnifferFilterIpv4Tcp(frame.data(), frame.size(), &outLen));
    CHECK(outLen == frame.size());

    // Ethernet minimum-frame padding is not part of the IP datagram.
    std::vector<uint8_t> padded = frame;
    for (int i = 0; i < 8; ++i) padded.push_back(0xAAu);
    CHECK(netSnifferFilterIpv4Tcp(padded.data(), padded.size(), &outLen));
    CHECK(outLen == frame.size());

    // Empty TCP payload still has a complete IPv4 + TCP header.
    std::vector<uint8_t> emptyPayload = makeIpv4TcpFrame(0);
    CHECK(netSnifferFilterIpv4Tcp(emptyPayload.data(), emptyPayload.size(), &outLen));
    CHECK(outLen == emptyPayload.size());

    // Non-IPv4 ethertypes.
    std::vector<uint8_t> arp = frame;
    arp[12] = 0x08u;
    arp[13] = 0x06u;
    CHECK_FALSE(netSnifferFilterIpv4Tcp(arp.data(), arp.size(), &outLen));
    std::vector<uint8_t> ipv6 = frame;
    ipv6[12] = 0x86u;
    ipv6[13] = 0xDDu;
    CHECK_FALSE(netSnifferFilterIpv4Tcp(ipv6.data(), ipv6.size(), &outLen));

    // Non-TCP IPv4 (UDP).
    std::vector<uint8_t> udp = frame;
    udp[14u + 9u] = 17u;
    CHECK_FALSE(netSnifferFilterIpv4Tcp(udp.data(), udp.size(), &outLen));

    // Malformed/truncated frames must be rejected before reading headers.
    CHECK_FALSE(netSnifferFilterIpv4Tcp(nullptr, frame.size(), &outLen));
    CHECK_FALSE(netSnifferFilterIpv4Tcp(frame.data(), 13u, &outLen));
    CHECK_FALSE(netSnifferFilterIpv4Tcp(frame.data(), 14u + 20u + 19u, &outLen));

    std::vector<uint8_t> badVersion = frame;
    badVersion[14u] = 0x65u;
    CHECK_FALSE(netSnifferFilterIpv4Tcp(badVersion.data(), badVersion.size(), &outLen));

    std::vector<uint8_t> badIhl = frame;
    badIhl[14u] = 0x44u;
    CHECK_FALSE(netSnifferFilterIpv4Tcp(badIhl.data(), badIhl.size(), &outLen));

    std::vector<uint8_t> shortTotal = frame;
    shortTotal[14u + 2u] = 0u;
    shortTotal[14u + 3u] = 30u;
    CHECK_FALSE(netSnifferFilterIpv4Tcp(shortTotal.data(), shortTotal.size(), &outLen));

    std::vector<uint8_t> beyondFrame = frame;
    beyondFrame[14u + 2u] = 0u;
    beyondFrame[14u + 3u] = 200u;
    CHECK_FALSE(netSnifferFilterIpv4Tcp(beyondFrame.data(), beyondFrame.size(), &outLen));

    std::vector<uint8_t> fragment = frame;
    fragment[14u + 6u] = 0x20u;
    fragment[14u + 7u] = 0x00u;
    CHECK_FALSE(netSnifferFilterIpv4Tcp(fragment.data(), fragment.size(), &outLen));

    std::vector<uint8_t> badTcpHdr = frame;
    badTcpHdr[14u + 20u + 12u] = 0x40u;
    CHECK_FALSE(netSnifferFilterIpv4Tcp(badTcpHdr.data(), badTcpHdr.size(), &outLen));

    std::vector<uint8_t> tcpTooLong = frame;
    tcpTooLong[14u + 20u + 12u] = 0xF0u;
    CHECK_FALSE(netSnifferFilterIpv4Tcp(tcpTooLong.data(), tcpTooLong.size(), &outLen));
}

TEST_CASE("ring copies frames in order, pops FIFO, drops new frames when full") {
    NetSnifferRing ring;
    NetSnifferRingSlot slots[2];
    netSnifferRingInit(&ring, slots, 2u, 8u);
    CHECK(netSnifferRingDepth(&ring) == 0u);

    uint8_t f1[] = {1, 2, 3, 4};
    uint8_t f2[] = {5, 6, 7};
    uint8_t f3[] = {9, 8};
    CHECK(netSnifferRingPush(&ring, f1, sizeof(f1), 10u));
    f1[0] = 99u;   // ring must hold a copy, not a pointer
    CHECK(netSnifferRingPush(&ring, f2, sizeof(f2), 20u));
    CHECK(netSnifferRingDepth(&ring) == 2u);

    // Queue full: drop the new frame, never block or overwrite queued data.
    CHECK_FALSE(netSnifferRingPush(&ring, f3, sizeof(f3), 30u));
    CHECK(ring.drops.load() == 1u);
    CHECK(netSnifferRingDepth(&ring) == 2u);

    const uint8_t* ptr = nullptr;
    size_t len = 0;
    uint32_t ms = 0;
    CHECK(netSnifferRingPeek(&ring, &ptr, &len, &ms));
    CHECK(len == 4u);
    CHECK(ms == 10u);
    CHECK(ptr != nullptr);
    CHECK(ptr[0] == 1u);
    CHECK(ptr[3] == 4u);

    // Oversize frame is also dropped and counted without entering the ring.
    uint8_t big[9] = {0};
    while (netSnifferRingPop(&ring)) {}
    CHECK_FALSE(netSnifferRingPush(&ring, big, sizeof(big), 40u));
    CHECK(ring.drops.load() == 2u);
    CHECK(netSnifferRingDepth(&ring) == 0u);

    CHECK(netSnifferRingPush(&ring, f1, 1u, 50u));
    CHECK(netSnifferRingPush(&ring, f2, sizeof(f2), 60u));
    CHECK_FALSE(netSnifferRingPush(&ring, f3, sizeof(f3), 70u));
    CHECK(ring.drops.load() == 3u);

    CHECK(netSnifferRingPeek(&ring, &ptr, &len, &ms));
    CHECK(len == 1u);
    CHECK(ms == 50u);
    CHECK(ptr[0] == 99u);   // value copied at push time
    CHECK(netSnifferRingPop(&ring));

    CHECK(netSnifferRingPeek(&ring, &ptr, &len, &ms));
    CHECK(len == 3u);
    CHECK(ms == 60u);
    CHECK(ptr[0] == 5u);
    CHECK(ptr[2] == 7u);
    CHECK(netSnifferRingPop(&ring));
    CHECK_FALSE(netSnifferRingPop(&ring));
    CHECK_FALSE(netSnifferRingPeek(&ring, &ptr, &len, &ms));
}

TEST_CASE("hook: tap reads pbuf, previous input runs after and its result is returned") {
    std::vector<uint8_t> frame = makeIpv4TcpFrame(4);
    const std::vector<uint8_t> original = frame;
    int order = 0;
    int tapCalls = 0;
    int prevCalls = 0;
    bool prevAfterTap = false;
    const uint8_t* seenData = nullptr;
    size_t seenLen = 0;
    uint32_t seenMs = 0;

    int result = netSnifferTapThenPrev(
        [&]() {
            ++tapCalls;
            order = 1;
            seenData = frame.data();
            seenLen = frame.size();
            seenMs = 77u;
        },
        [&]() -> int {
            ++prevCalls;
            prevAfterTap = (order == 1);
            order = 2;
            return -12;   // input error result must pass through unchanged
        });

    CHECK(result == -12);
    CHECK(tapCalls == 1);
    CHECK(prevCalls == 1);
    CHECK(prevAfterTap);
    CHECK(seenData == frame.data());
    CHECK(seenLen == original.size());
    CHECK(seenMs == 77u);
    CHECK(sameBytes(frame, original));

    // Second variation: success result, tap filters+queues without changing bytes.
    NetSnifferRing ring;
    NetSnifferRingSlot slots[2];
    netSnifferRingInit(&ring, slots, 2u, NET_SNIFFER_FRAME_MAX_BYTES);
    bool queued = false;
    int rc = netSnifferTapThenPrev(
        [&]() {
            size_t frameLen = 0;
            if (netSnifferFilterIpv4Tcp(frame.data(), frame.size(), &frameLen)) {
                queued = netSnifferRingPush(&ring, frame.data(), frameLen, 123u);
            }
        },
        []() -> int { return 0; });
    CHECK(rc == 0);
    CHECK(queued);
    const uint8_t* ptr = nullptr;
    size_t len = 0;
    uint32_t ms = 0;
    CHECK(netSnifferRingPeek(&ring, &ptr, &len, &ms));
    CHECK(len == original.size());
    CHECK(ms == 123u);
    CHECK(ptr != nullptr);
    CHECK(memcmp(ptr, original.data(), len) == 0);
    CHECK(sameBytes(frame, original));
}
