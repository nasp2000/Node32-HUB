#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "../../chatgpt/src/net_sniffer_capture.h"
#include "../../chatgpt/src/net_sniffer_proto.h"
#include "../../chatgpt/src/net_sniffer_match.h"
#include "../../chatgpt/src/net_sniffer_symbols.h"
#include "../../chatgpt/src/net_sniffer_endpoints.h"
#include "../../chatgpt/src/net_sniffer_tcp.h"
#include "../../chatgpt/src/net_sniffer_modbus_tcp.h"
#include "../../chatgpt/src/net_sniffer_s7.h"
#include "../../chatgpt/src/net_sniffer_fins.h"
#include "../../chatgpt/src/net_sniffer_guess.h"
#include "../../chatgpt/src/net_sniffer_sample.h"
#include "../../chatgpt/src/net_sniffer_store.h"

#include <stdio.h>
#include <string.h>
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


// ---------------------------------------------------------------------------
// Phase 2 fixtures: inline TCP/Modbus TCP frames (no sockets, no network).
// ---------------------------------------------------------------------------

static std::vector<uint8_t> asciiBytes(const char* s) {
    std::vector<uint8_t> out;
    for (size_t i = 0; s[i] != '\0'; ++i) out.push_back((uint8_t)s[i]);
    return out;
}

static std::vector<uint8_t> makeTcpFrame(uint32_t srcIp, uint32_t dstIp,
                                         uint16_t srcPort, uint16_t dstPort,
                                         uint32_t seq, uint8_t flags,
                                         const uint8_t* payload, size_t payloadLen) {
    size_t totalIp = 20u + 20u + payloadLen;
    std::vector<uint8_t> f(14u + totalIp, 0u);
    f[12] = 0x08u;
    f[13] = 0x00u;
    const size_t ip = 14u;
    f[ip] = 0x45u;
    f[ip + 2u] = (uint8_t)((totalIp >> 8) & 0xFFu);
    f[ip + 3u] = (uint8_t)(totalIp & 0xFFu);
    f[ip + 6u] = 0x40u;   // DF, not fragmented
    f[ip + 9u] = 6u;      // TCP
    f[ip + 12u] = (uint8_t)((srcIp >> 24) & 0xFFu);
    f[ip + 13u] = (uint8_t)((srcIp >> 16) & 0xFFu);
    f[ip + 14u] = (uint8_t)((srcIp >> 8) & 0xFFu);
    f[ip + 15u] = (uint8_t)(srcIp & 0xFFu);
    f[ip + 16u] = (uint8_t)((dstIp >> 24) & 0xFFu);
    f[ip + 17u] = (uint8_t)((dstIp >> 16) & 0xFFu);
    f[ip + 18u] = (uint8_t)((dstIp >> 8) & 0xFFu);
    f[ip + 19u] = (uint8_t)(dstIp & 0xFFu);
    const size_t tcp = ip + 20u;
    f[tcp + 0u] = (uint8_t)((srcPort >> 8) & 0xFFu);
    f[tcp + 1u] = (uint8_t)(srcPort & 0xFFu);
    f[tcp + 2u] = (uint8_t)((dstPort >> 8) & 0xFFu);
    f[tcp + 3u] = (uint8_t)(dstPort & 0xFFu);
    f[tcp + 4u] = (uint8_t)((seq >> 24) & 0xFFu);
    f[tcp + 5u] = (uint8_t)((seq >> 16) & 0xFFu);
    f[tcp + 6u] = (uint8_t)((seq >> 8) & 0xFFu);
    f[tcp + 7u] = (uint8_t)(seq & 0xFFu);
    f[tcp + 12u] = 0x50u;
    f[tcp + 13u] = flags;
    if (payload && payloadLen > 0u) {
        memcpy(f.data() + 14u + 40u, payload, payloadLen);
    }
    return f;
}

static std::vector<uint8_t> respPduFixture() {
    std::vector<uint8_t> pdu;
    pdu.push_back(0x03u);
    pdu.push_back(0x04u);
    pdu.push_back(0x00u);
    pdu.push_back(0x0Au);
    pdu.push_back(0x00u);
    pdu.push_back(0x0Bu);
    return pdu;
}

static std::vector<uint8_t> makeMbapFrame(uint16_t transactionId, uint8_t unitId,
                                          const std::vector<uint8_t>& pdu) {
    std::vector<uint8_t> f(7u + pdu.size(), 0u);
    f[0] = (uint8_t)((transactionId >> 8) & 0xFFu);
    f[1] = (uint8_t)(transactionId & 0xFFu);
    f[2] = 0u;
    f[3] = 0u;
    uint16_t mbapLen = (uint16_t)(1u + pdu.size());
    f[4] = (uint8_t)((mbapLen >> 8) & 0xFFu);
    f[5] = (uint8_t)(mbapLen & 0xFFu);
    f[6] = unitId;
    for (size_t i = 0; i < pdu.size(); ++i) f[7u + i] = pdu[i];
    return f;
}

struct ChunkCollector {
    std::vector<uint8_t> bytes;
    uint32_t count;
    uint32_t partialChunks;
    uint32_t discontinuityCount;
    uint32_t resetCount;
    uint8_t firstQuality;
    uint8_t lastQuality;
    uint8_t lastDirection;

    ChunkCollector()
        : count(0), partialChunks(0), discontinuityCount(0), resetCount(0),
          firstQuality(NET_SNIFFER_QUALITY_OK), lastQuality(NET_SNIFFER_QUALITY_OK),
          lastDirection(0) {}
};

static void collectTcpChunk(void* user, uint32_t slot, const NetSnifferTcpChunk* chunk) {
    (void)slot;
    ChunkCollector* c = (ChunkCollector*)user;
    if (c->count == 0u) c->firstQuality = chunk->quality;
    c->lastQuality = chunk->quality;
    c->lastDirection = chunk->direction;
    if (chunk->quality != NET_SNIFFER_QUALITY_OK) c->partialChunks++;
    if (chunk->discontinuity) c->discontinuityCount++;
    c->bytes.insert(c->bytes.end(), chunk->data, chunk->data + chunk->len);
    c->count++;
}

static void collectTcpReset(void* user, uint32_t slot) {
    (void)slot;
    ChunkCollector* c = (ChunkCollector*)user;
    c->resetCount++;
}

struct ObsCollector {
    std::vector<NetSnifferObservation> obs;
    uint32_t count;

    ObsCollector() : count(0) {}
};

static void collectObs(void* user, const NetSnifferObservation* obs) {
    ObsCollector* c = (ObsCollector*)user;
    c->obs.push_back(*obs);
    c->count++;
}

TEST_CASE("TCP parse: valid IPv4/TCP header + payload fields; malformed rejected") {
    uint8_t payload[] = {0x01, 0x02, 0x03};
    std::vector<uint8_t> frame = makeTcpFrame(0xC0A8010Au, 0xC0A80114u, 50000u, 502u,
                                             1234u, 0x18u, payload, sizeof(payload));
    NetSnifferTcpSegment seg;
    CHECK(netSnifferTcpParseFrame(frame.data(), frame.size(), &seg));
    CHECK(seg.srcIp == 0xC0A8010Au);
    CHECK(seg.dstIp == 0xC0A80114u);
    CHECK(seg.srcPort == 50000u);
    CHECK(seg.dstPort == 502u);
    CHECK(seg.seq == 1234u);
    CHECK(seg.flags == 0x18u);
    CHECK(seg.payloadLen == 3u);
    CHECK(memcmp(seg.payload, payload, sizeof(payload)) == 0);

    std::vector<uint8_t> badEth = frame;
    badEth[12] = 0x86u;
    badEth[13] = 0xDDu;
    CHECK_FALSE(netSnifferTcpParseFrame(badEth.data(), badEth.size(), &seg));
    CHECK_FALSE(netSnifferTcpParseFrame(nullptr, 0u, &seg));
    CHECK_FALSE(netSnifferTcpParseFrame(frame.data(), frame.size() - 1u, &seg));
}

TEST_CASE("TCP passive: flow correlation, reassembly, retransmission, reorder, timeout") {
    NetSnifferTcpFlow flows[2];
    NetSnifferTcpTable table;
    netSnifferTcpTableInit(&table, flows, 2u);
    ChunkCollector col;

    const uint32_t cIp = 0xC0A8010Au;
    const uint32_t sIp = 0xC0A80114u;
    std::vector<uint8_t> syn = makeTcpFrame(cIp, sIp, 50000u, 502u, 100u,
                                            NET_SNIFFER_TCP_FLAG_SYN, nullptr, 0u);
    CHECK(netSnifferTcpFeedFrame(&table, syn.data(), syn.size(), 1000u,
                                 collectTcpChunk, collectTcpReset, &col));
    CHECK(table.active == 1u);
    CHECK(table.created == 1u);
    CHECK(col.count == 0u);

    std::vector<uint8_t> synAck = makeTcpFrame(sIp, cIp, 502u, 50000u, 900u,
                                               (uint8_t)(NET_SNIFFER_TCP_FLAG_SYN |
                                                         NET_SNIFFER_TCP_FLAG_ACK),
                                               nullptr, 0u);
    CHECK(netSnifferTcpFeedFrame(&table, synAck.data(), synAck.size(), 1000u,
                                 collectTcpChunk, collectTcpReset, &col));
    CHECK(table.active == 1u);

    std::vector<uint8_t> abcd = asciiBytes("ABCD");
    std::vector<uint8_t> f1 = makeTcpFrame(cIp, sIp, 50000u, 502u, 101u,
                                           NET_SNIFFER_TCP_FLAG_ACK,
                                           abcd.data(), abcd.size());
    CHECK(netSnifferTcpFeedFrame(&table, f1.data(), f1.size(), 1010u,
                                 collectTcpChunk, collectTcpReset, &col));
    CHECK(col.count == 1u);
    CHECK(col.firstQuality == NET_SNIFFER_QUALITY_OK);
    CHECK(col.lastDirection == 0u);
    CHECK(sameBytes(col.bytes, asciiBytes("ABCD")));

    // Exact retransmission is ignored and counted.
    CHECK(netSnifferTcpFeedFrame(&table, f1.data(), f1.size(), 1020u,
                                 collectTcpChunk, collectTcpReset, &col));
    CHECK(col.count == 1u);
    CHECK(table.retransmissions == 1u);
    CHECK(table.duplicates == 1u);

    // Partial overlap: only the new suffix is delivered.
    std::vector<uint8_t> cdef = asciiBytes("CDEF");
    std::vector<uint8_t> f2 = makeTcpFrame(cIp, sIp, 50000u, 502u, 103u,
                                           NET_SNIFFER_TCP_FLAG_ACK,
                                           cdef.data(), cdef.size());
    CHECK(netSnifferTcpFeedFrame(&table, f2.data(), f2.size(), 1030u,
                                 collectTcpChunk, collectTcpReset, &col));
    CHECK(col.count == 2u);
    CHECK(table.retransmissions == 2u);
    CHECK(sameBytes(col.bytes, asciiBytes("ABCDEF")));

    // Out-of-order segment within the reorder window, then the gap fill.
    std::vector<uint8_t> klm = asciiBytes("KLM");
    std::vector<uint8_t> ooo = makeTcpFrame(cIp, sIp, 50000u, 502u, 110u,
                                            NET_SNIFFER_TCP_FLAG_ACK,
                                            klm.data(), klm.size());
    CHECK(netSnifferTcpFeedFrame(&table, ooo.data(), ooo.size(), 1040u,
                                 collectTcpChunk, collectTcpReset, &col));
    CHECK(col.count == 2u);
    CHECK(table.outOfOrder == 1u);

    std::vector<uint8_t> ghi = asciiBytes("GHI");
    std::vector<uint8_t> fill = makeTcpFrame(cIp, sIp, 50000u, 502u, 107u,
                                             NET_SNIFFER_TCP_FLAG_ACK,
                                             ghi.data(), ghi.size());
    CHECK(netSnifferTcpFeedFrame(&table, fill.data(), fill.size(), 1050u,
                                 collectTcpChunk, collectTcpReset, &col));
    CHECK(col.count == 4u);
    CHECK(table.outOfOrder == 1u);
    CHECK(table.gaps == 0u);
    CHECK(sameBytes(col.bytes, asciiBytes("ABCDEFGHIKLM")));
    CHECK(col.partialChunks == 0u);

    // Reverse direction maps to the same flow (correlation by bidirectional tuple).
    std::vector<uint8_t> xy = asciiBytes("XY");
    std::vector<uint8_t> resp = makeTcpFrame(sIp, cIp, 502u, 50000u, 901u,
                                             NET_SNIFFER_TCP_FLAG_ACK,
                                             xy.data(), xy.size());
    CHECK(netSnifferTcpFeedFrame(&table, resp.data(), resp.size(), 1060u,
                                 collectTcpChunk, collectTcpReset, &col));
    CHECK(table.active == 1u);
    CHECK(table.created == 1u);
    CHECK(col.lastDirection == 1u);
    CHECK(sameBytes(col.bytes, asciiBytes("ABCDEFGHIKLMXY")));

    uint32_t resetsBefore = col.resetCount;
    netSnifferTcpAge(&table, 1060u + NET_SNIFFER_TCP_TIMEOUT_MS,
                     NET_SNIFFER_TCP_TIMEOUT_MS, collectTcpReset, &col);
    CHECK(table.active == 0u);
    CHECK(table.expired == 1u);
    CHECK(col.resetCount == resetsBefore + 1u);
}

TEST_CASE("TCP gaps: stale reorder window and oversized jump mark partial quality") {
    NetSnifferTcpFlow flows[1];
    NetSnifferTcpTable table;
    netSnifferTcpTableInit(&table, flows, 1u);
    ChunkCollector col;
    const uint32_t cIp = 0xC0A8010Au;
    const uint32_t sIp = 0xC0A80114u;

    std::vector<uint8_t> syn = makeTcpFrame(cIp, sIp, 50000u, 502u, 1000u,
                                            NET_SNIFFER_TCP_FLAG_SYN, nullptr, 0u);
    CHECK(netSnifferTcpFeedFrame(&table, syn.data(), syn.size(), 1000u,
                                 collectTcpChunk, collectTcpReset, &col));
    std::vector<uint8_t> ab = asciiBytes("AB");
    std::vector<uint8_t> first = makeTcpFrame(cIp, sIp, 50000u, 502u, 1001u,
                                              NET_SNIFFER_TCP_FLAG_ACK,
                                              ab.data(), ab.size());
    CHECK(netSnifferTcpFeedFrame(&table, first.data(), first.size(), 1000u,
                                 collectTcpChunk, collectTcpReset, &col));
    std::vector<uint8_t> zz = asciiBytes("ZZ");
    std::vector<uint8_t> early = makeTcpFrame(cIp, sIp, 50000u, 502u, 1100u,
                                              NET_SNIFFER_TCP_FLAG_ACK,
                                              zz.data(), zz.size());
    CHECK(netSnifferTcpFeedFrame(&table, early.data(), early.size(), 1000u,
                                 collectTcpChunk, collectTcpReset, &col));
    CHECK(col.count == 1u);
    std::vector<uint8_t> qq = asciiBytes("QQ");
    std::vector<uint8_t> late = makeTcpFrame(cIp, sIp, 50000u, 502u, 1102u,
                                             NET_SNIFFER_TCP_FLAG_ACK,
                                             qq.data(), qq.size());
    CHECK(netSnifferTcpFeedFrame(&table, late.data(), late.size(), 2000u,
                                 collectTcpChunk, collectTcpReset, &col));
    CHECK(sameBytes(col.bytes, asciiBytes("ABZZQQ")));
    CHECK(table.gaps == 1u);
    CHECK(col.discontinuityCount == 1u);
    CHECK(col.firstQuality == NET_SNIFFER_QUALITY_OK);
    CHECK(col.lastQuality == NET_SNIFFER_QUALITY_PARTIAL);
    CHECK(col.partialChunks == 2u);

    // Fresh table for an oversized sequence jump (beyond reorder window).
    netSnifferTcpTableReset(&table);
    ChunkCollector col2;
    std::vector<uint8_t> syn2 = makeTcpFrame(cIp, sIp, 50001u, 502u, 100u,
                                             NET_SNIFFER_TCP_FLAG_SYN, nullptr, 0u);
    CHECK(netSnifferTcpFeedFrame(&table, syn2.data(), syn2.size(), 3000u,
                                 collectTcpChunk, collectTcpReset, &col2));
    std::vector<uint8_t> a = asciiBytes("A");
    std::vector<uint8_t> da = makeTcpFrame(cIp, sIp, 50001u, 502u, 101u,
                                           NET_SNIFFER_TCP_FLAG_ACK, a.data(), a.size());
    CHECK(netSnifferTcpFeedFrame(&table, da.data(), da.size(), 3000u,
                                 collectTcpChunk, collectTcpReset, &col2));
    std::vector<uint8_t> b = asciiBytes("B");
    std::vector<uint8_t> db = makeTcpFrame(cIp, sIp, 50001u, 502u, 3000u,
                                           NET_SNIFFER_TCP_FLAG_ACK, b.data(), b.size());
    CHECK(netSnifferTcpFeedFrame(&table, db.data(), db.size(), 3010u,
                                 collectTcpChunk, collectTcpReset, &col2));
    CHECK(sameBytes(col2.bytes, asciiBytes("AB")));
    CHECK(table.gaps == 1u);
    CHECK(col2.firstQuality == NET_SNIFFER_QUALITY_OK);
    CHECK(col2.lastQuality == NET_SNIFFER_QUALITY_PARTIAL);
    CHECK(col2.partialChunks == 1u);
    CHECK(col2.discontinuityCount == 1u);
}

TEST_CASE("Modbus TCP decode: reads, writes, correlation and exceptions") {
    NetSnifferModbusCtx ctx;
    netSnifferModbusCtxInit(&ctx);
    ObsCollector col;
    const uint32_t cIp = 0xC0A8010Au;
    const uint32_t sIp = 0xC0A80114u;
    NetSnifferTuple reqTuple = {cIp, sIp, 50000u, 502u};
    NetSnifferTuple respTuple = {sIp, cIp, 502u, 50000u};

    // FC3 read request split across two chunks, then response split too.
    std::vector<uint8_t> reqPdu = {0x03, 0x00, 0x64, 0x00, 0x02};
    std::vector<uint8_t> respPdu = {0x03, 0x04, 0x00, 0x0A, 0x00, 0x0B};
    std::vector<uint8_t> req = makeMbapFrame(7u, 1u, reqPdu);
    std::vector<uint8_t> resp = makeMbapFrame(7u, 1u, respPdu);
    netSnifferModbusFeed(&ctx, &reqTuple, 0u, req.data(), 5u, 1000u,
                         NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    CHECK(col.count == 0u);
    netSnifferModbusFeed(&ctx, &reqTuple, 0u, req.data() + 5u, req.size() - 5u,
                         1000u, NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    CHECK(col.count == 0u);
    netSnifferModbusFeed(&ctx, &respTuple, 1u, resp.data(), resp.size(), 1010u,
                         NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    REQUIRE(col.count == 2u);
    REQUIRE(col.obs.size() == 2u);
    CHECK(col.obs[0].address == 100u);
    CHECK(col.obs[0].value == 10u);
    CHECK(col.obs[0].kind == NET_SNIFFER_OBS_READ_HOLDING_REGISTERS);
    CHECK(col.obs[0].functionCode == 3u);
    CHECK(col.obs[0].transactionId == 7u);
    CHECK(col.obs[0].unitId == 1u);
    CHECK(col.obs[0].protocol == NET_SNIFFER_PROTO_MODBUS_TCP);
    CHECK(col.obs[0].quality == NET_SNIFFER_QUALITY_OK);
    CHECK(col.obs[0].correlated == 1u);
    CHECK(col.obs[0].peerIp == sIp);
    CHECK(col.obs[0].peerPort == 502u);
    CHECK(col.obs[0].ms == 1010u);
    CHECK(col.obs[1].address == 101u);
    CHECK(col.obs[1].value == 11u);

    // FC6 write single register: observed on request, echo response consumes pending.
    std::vector<uint8_t> fc6ReqPdu = {0x06, 0x00, 0x0A, 0x12, 0x34};
    std::vector<uint8_t> fc6Req = makeMbapFrame(8u, 1u, fc6ReqPdu);
    std::vector<uint8_t> fc6Resp = makeMbapFrame(8u, 1u, fc6ReqPdu);
    netSnifferModbusFeed(&ctx, &reqTuple, 0u, fc6Req.data(), fc6Req.size(), 1100u,
                         NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    REQUIRE(col.count == 3u);
    CHECK(col.obs[2].kind == NET_SNIFFER_OBS_WRITE_SINGLE_REGISTER);
    CHECK(col.obs[2].address == 10u);
    CHECK(col.obs[2].value == 0x1234u);
    netSnifferModbusFeed(&ctx, &respTuple, 1u, fc6Resp.data(), fc6Resp.size(), 1110u,
                         NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    CHECK(col.count == 3u);
    CHECK(netSnifferModbusFindPending(&ctx, 8u, 1u) == -1);

    // FC16 write multiple registers.
    std::vector<uint8_t> fc16ReqPdu = {0x10, 0x00, 0x10, 0x00, 0x02, 0x04,
                                       0x00, 0x05, 0x00, 0x06};
    std::vector<uint8_t> fc16Req = makeMbapFrame(9u, 1u, fc16ReqPdu);
    std::vector<uint8_t> fc16RespPdu = {0x10, 0x00, 0x10, 0x00, 0x02};
    std::vector<uint8_t> fc16Resp = makeMbapFrame(9u, 1u, fc16RespPdu);
    netSnifferModbusFeed(&ctx, &reqTuple, 0u, fc16Req.data(), fc16Req.size(), 1200u,
                         NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    REQUIRE(col.count == 5u);
    CHECK(col.obs[3].address == 16u);
    CHECK(col.obs[3].value == 5u);
    CHECK(col.obs[3].kind == NET_SNIFFER_OBS_WRITE_MULTIPLE_REGISTERS);
    CHECK(col.obs[4].address == 17u);
    CHECK(col.obs[4].value == 6u);
    netSnifferModbusFeed(&ctx, &respTuple, 1u, fc16Resp.data(), fc16Resp.size(), 1210u,
                         NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    CHECK(col.count == 5u);

    // FC1 read coils response bits LSB-first.
    std::vector<uint8_t> fc1ReqPdu = {0x01, 0x00, 0x00, 0x00, 0x0A};
    std::vector<uint8_t> fc1Req = makeMbapFrame(10u, 1u, fc1ReqPdu);
    std::vector<uint8_t> fc1RespPdu = {0x01, 0x02, 0xCD, 0x01};
    std::vector<uint8_t> fc1Resp = makeMbapFrame(10u, 1u, fc1RespPdu);
    netSnifferModbusFeed(&ctx, &reqTuple, 0u, fc1Req.data(), fc1Req.size(), 1300u,
                         NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    netSnifferModbusFeed(&ctx, &respTuple, 1u, fc1Resp.data(), fc1Resp.size(), 1310u,
                         NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    REQUIRE(col.count == 15u);
    CHECK(col.obs[5].address == 0u);
    CHECK(col.obs[5].value == 1u);
    CHECK(col.obs[5].kind == NET_SNIFFER_OBS_READ_COILS);
    CHECK(col.obs[6].address == 1u);
    CHECK(col.obs[6].value == 0u);
    CHECK(col.obs[14].address == 9u);
    CHECK(col.obs[14].value == 0u);

    // FC15 write multiple coils (3 coils: 1,0,1).
    std::vector<uint8_t> fc15ReqPdu = {0x0F, 0x00, 0x20, 0x00, 0x03, 0x01, 0x05};
    std::vector<uint8_t> fc15Req = makeMbapFrame(12u, 1u, fc15ReqPdu);
    std::vector<uint8_t> fc15RespPdu = {0x0F, 0x00, 0x20, 0x00, 0x03};
    std::vector<uint8_t> fc15Resp = makeMbapFrame(12u, 1u, fc15RespPdu);
    netSnifferModbusFeed(&ctx, &reqTuple, 0u, fc15Req.data(), fc15Req.size(), 1400u,
                         NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    REQUIRE(col.count == 18u);
    CHECK(col.obs[15].address == 32u);
    CHECK(col.obs[15].value == 1u);
    CHECK(col.obs[16].address == 33u);
    CHECK(col.obs[16].value == 0u);
    CHECK(col.obs[17].address == 34u);
    CHECK(col.obs[17].value == 1u);
    CHECK(col.obs[15].kind == NET_SNIFFER_OBS_WRITE_MULTIPLE_COILS);
    netSnifferModbusFeed(&ctx, &respTuple, 1u, fc15Resp.data(), fc15Resp.size(), 1410u,
                         NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    CHECK(col.count == 18u);

    // Exception response correlated with the pending read request.
    std::vector<uint8_t> excReq = makeMbapFrame(11u, 1u, reqPdu);
    std::vector<uint8_t> excRespPdu = {0x83, 0x02};
    std::vector<uint8_t> excResp = makeMbapFrame(11u, 1u, excRespPdu);
    netSnifferModbusFeed(&ctx, &reqTuple, 0u, excReq.data(), excReq.size(), 1500u,
                         NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    netSnifferModbusFeed(&ctx, &respTuple, 1u, excResp.data(), excResp.size(), 1510u,
                         NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    REQUIRE(col.count == 19u);
    const NetSnifferObservation& last = col.obs[18];
    CHECK(last.kind == NET_SNIFFER_OBS_EXCEPTION);
    CHECK(last.functionCode == 3u);
    CHECK(last.exceptionCode == 2u);
    CHECK(last.value == 2u);
    CHECK(last.address == 100u);
    CHECK(last.correlated == 1u);
    CHECK(last.quality == NET_SNIFFER_QUALITY_OK);
}

TEST_CASE("Modbus TCP malformed/truncated/resync: no invented values, partial quality") {
    NetSnifferModbusCtx ctx;
    netSnifferModbusCtxInit(&ctx);
    ObsCollector col;
    const uint32_t cIp = 0xC0A8010Au;
    const uint32_t sIp = 0xC0A80114u;
    NetSnifferTuple reqTuple = {cIp, sIp, 50000u, 502u};
    NetSnifferTuple respTuple = {sIp, cIp, 502u, 50000u};

    // Wrong response byte count (request asks 2 registers = 4 bytes, reply says 2).
    std::vector<uint8_t> reqPdu = {0x03, 0x00, 0x64, 0x00, 0x02};
    std::vector<uint8_t> req = makeMbapFrame(20u, 1u, reqPdu);
    std::vector<uint8_t> badRespPdu = {0x03, 0x02, 0x00, 0x0A};
    std::vector<uint8_t> badResp = makeMbapFrame(20u, 1u, badRespPdu);
    netSnifferModbusFeed(&ctx, &reqTuple, 0u, req.data(), req.size(), 2000u,
                         NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    netSnifferModbusFeed(&ctx, &respTuple, 1u, badResp.data(), badResp.size(), 2010u,
                         NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    CHECK(col.count == 0u);
    CHECK(ctx.framesMalformed == 1u);

    // Response without a pending request cannot invent an address.
    std::vector<uint8_t> orphan = makeMbapFrame(21u, 1u, respPduFixture());
    netSnifferModbusFeed(&ctx, &respTuple, 1u, orphan.data(), orphan.size(), 2020u,
                         NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    CHECK(col.count == 0u);
    CHECK(ctx.unmatched == 1u);

    // Truncated frame alone emits nothing; garbage before a valid response
    // resyncs, marks that frame partial and does not mutate the input bytes.
    std::vector<uint8_t> req2 = makeMbapFrame(40u, 1u, reqPdu);
    netSnifferModbusFeed(&ctx, &reqTuple, 0u, req2.data(), req2.size(), 2100u,
                         NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    std::vector<uint8_t> resp2Pdu = {0x03, 0x04, 0x00, 0x14, 0x00, 0x15};
    std::vector<uint8_t> resp2 = makeMbapFrame(40u, 1u, resp2Pdu);
    std::vector<uint8_t> garbageResp;
    garbageResp.push_back(0xAAu);
    garbageResp.push_back(0xBBu);
    garbageResp.push_back(0x00u);
    garbageResp.insert(garbageResp.end(), resp2.begin(), resp2.end());
    std::vector<uint8_t> garbageCopy = garbageResp;
    netSnifferModbusFeed(&ctx, &respTuple, 1u, garbageResp.data(), garbageResp.size(),
                         2110u, NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    REQUIRE(col.count == 2u);
    CHECK(sameBytes(garbageResp, garbageCopy));
    CHECK(ctx.resyncSkips > 0u);
    CHECK(col.obs[0].address == 100u);
    CHECK(col.obs[0].value == 20u);
    CHECK(col.obs[0].quality == NET_SNIFFER_QUALITY_PARTIAL);
    CHECK(col.obs[0].correlated == 1u);

    // Truncated response prefix stays buffered until the rest arrives.
    NetSnifferModbusCtx ctx2;
    netSnifferModbusCtxInit(&ctx2);
    ObsCollector col2;
    std::vector<uint8_t> req3 = makeMbapFrame(50u, 1u, reqPdu);
    netSnifferModbusFeed(&ctx2, &reqTuple, 0u, req3.data(), req3.size(), 2200u,
                         NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col2);
    std::vector<uint8_t> resp3 = makeMbapFrame(50u, 1u, resp2Pdu);
    netSnifferModbusFeed(&ctx2, &respTuple, 1u, resp3.data(), 6u, 2210u,
                         NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col2);
    CHECK(col2.count == 0u);
    netSnifferModbusFeed(&ctx2, &respTuple, 1u, resp3.data() + 6u, resp3.size() - 6u,
                         2210u, NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col2);
    REQUIRE(col2.count == 2u);
    CHECK(col2.obs[0].value == 20u);
    CHECK(col2.obs[0].quality == NET_SNIFFER_QUALITY_OK);
}

TEST_CASE("Store: last value/count/timestamps, LRU eviction and expiry") {
    NetSnifferValueEntry entries[2];
    NetSnifferStore store;
    netSnifferStoreInit(&store, entries, 2u);
    NetSnifferObservation obs;
    memset(&obs, 0, sizeof(obs));
    obs.protocol = NET_SNIFFER_PROTO_MODBUS_TCP;
    obs.peerIp = 0xC0A80114u;
    obs.peerPort = 502u;
    obs.unitId = 1u;
    obs.functionCode = 3u;
    obs.kind = NET_SNIFFER_OBS_READ_HOLDING_REGISTERS;
    obs.quality = NET_SNIFFER_QUALITY_OK;

    obs.address = 100u;
    obs.value = 10u;
    obs.ms = 100u;
    CHECK(netSnifferStoreObserveEntry(&store, &obs));
    CHECK(store.active == 1u);
    CHECK(store.updates == 1u);
    obs.value = 11u;
    obs.ms = 200u;
    obs.quality = NET_SNIFFER_QUALITY_PARTIAL;
    CHECK(netSnifferStoreObserveEntry(&store, &obs));
    CHECK(store.active == 1u);
    CHECK(entries[0].value == 11u);
    CHECK(entries[0].count == 2u);
    CHECK(entries[0].firstMs == 100u);
    CHECK(entries[0].lastMs == 200u);
    CHECK(entries[0].quality == NET_SNIFFER_QUALITY_PARTIAL);

    obs.address = 101u;
    obs.value = 20u;
    obs.ms = 250u;
    obs.quality = NET_SNIFFER_QUALITY_OK;
    CHECK(netSnifferStoreObserveEntry(&store, &obs));
    CHECK(store.active == 2u);

    // Table full: evicts the LRU entry (address 100, lastMs 200).
    obs.address = 102u;
    obs.value = 30u;
    obs.ms = 300u;
    CHECK(netSnifferStoreObserveEntry(&store, &obs));
    CHECK(store.active == 2u);
    CHECK(store.evictions == 1u);
    CHECK(entries[0].key.address == 102u);
    CHECK(entries[0].value == 30u);
    CHECK(entries[1].key.address == 101u);

    // Paginated/filtered query (API snapshot contract).
    NetSnifferValueEntry page[1];
    uint32_t total = 0u;
    CHECK(netSnifferStoreQuery(&store, 1u, 0u, 1u, page, 1u, &total) == 1u);
    CHECK(total == 2u);
    CHECK(page[0].key.address == 102u);
    CHECK(netSnifferStoreQuery(&store, 1u, 1u, 1u, page, 1u, &total) == 1u);
    CHECK(total == 2u);
    CHECK(page[0].key.address == 101u);
    CHECK(netSnifferStoreQuery(&store, 2u, 0u, 1u, page, 1u, &total) == 0u);
    CHECK(total == 0u);

    uint32_t removed = netSnifferStoreAge(&store, 300u + NET_SNIFFER_STORE_TTL_MS,
                                          NET_SNIFFER_STORE_TTL_MS);
    CHECK(removed == 2u);
    CHECK(store.active == 0u);
    CHECK(store.expires == 2u);
}

struct EndToEnd {
    NetSnifferModbusCtx* ctx;
    NetSnifferStore* store;
    ObsCollector* obs;
};

static void e2eObs(void* user, const NetSnifferObservation* obs) {
    EndToEnd* e = (EndToEnd*)user;
    e->obs->obs.push_back(*obs);
    e->obs->count++;
    netSnifferStoreObserveEntry(e->store, obs);
}

static void e2eTcpChunk(void* user, uint32_t slot, const NetSnifferTcpChunk* chunk) {
    (void)slot;
    EndToEnd* e = (EndToEnd*)user;
    netSnifferModbusFeed(e->ctx, &chunk->tuple, chunk->direction, chunk->data,
                         chunk->len, chunk->ms, chunk->quality,
                         chunk->discontinuity, e2eObs, e);
}

TEST_CASE("End-to-end TCP+Modbus+store fixture: request/response/retransmission") {
    NetSnifferTcpFlow flows[1];
    NetSnifferTcpTable table;
    netSnifferTcpTableInit(&table, flows, 1u);
    NetSnifferModbusCtx mctx;
    netSnifferModbusCtxInit(&mctx);
    NetSnifferValueEntry entries[8];
    NetSnifferStore store;
    netSnifferStoreInit(&store, entries, 8u);
    ObsCollector obsCol;
    EndToEnd e2e;
    e2e.ctx = &mctx;
    e2e.store = &store;
    e2e.obs = &obsCol;

    const uint32_t cIp = 0xC0A8010Au;
    const uint32_t sIp = 0xC0A80114u;
    std::vector<uint8_t> reqPdu = {0x03, 0x00, 0x64, 0x00, 0x02};
    std::vector<uint8_t> respPdu = {0x03, 0x04, 0x00, 0x0A, 0x00, 0x0B};
    std::vector<uint8_t> req = makeMbapFrame(7u, 1u, reqPdu);
    std::vector<uint8_t> resp = makeMbapFrame(7u, 1u, respPdu);

    std::vector<uint8_t> syn = makeTcpFrame(cIp, sIp, 50000u, 502u, 100u,
                                            NET_SNIFFER_TCP_FLAG_SYN, nullptr, 0u);
    std::vector<uint8_t> synAck = makeTcpFrame(sIp, cIp, 502u, 50000u, 900u,
                                               (uint8_t)(NET_SNIFFER_TCP_FLAG_SYN |
                                                         NET_SNIFFER_TCP_FLAG_ACK),
                                               nullptr, 0u);
    std::vector<uint8_t> reqTcp = makeTcpFrame(cIp, sIp, 50000u, 502u, 101u,
                                               NET_SNIFFER_TCP_FLAG_ACK,
                                               req.data(), req.size());
    std::vector<uint8_t> respTcp = makeTcpFrame(sIp, cIp, 502u, 50000u, 901u,
                                                NET_SNIFFER_TCP_FLAG_ACK,
                                                resp.data(), resp.size());

    CHECK(netSnifferTcpFeedFrame(&table, syn.data(), syn.size(), 1000u,
                                 e2eTcpChunk, nullptr, &e2e));
    CHECK(netSnifferTcpFeedFrame(&table, synAck.data(), synAck.size(), 1000u,
                                 e2eTcpChunk, nullptr, &e2e));
    CHECK(netSnifferTcpFeedFrame(&table, reqTcp.data(), reqTcp.size(), 1010u,
                                 e2eTcpChunk, nullptr, &e2e));
    CHECK(netSnifferTcpFeedFrame(&table, respTcp.data(), respTcp.size(), 1020u,
                                 e2eTcpChunk, nullptr, &e2e));

    CHECK(obsCol.count == 2u);
    CHECK(store.active == 2u);
    CHECK(store.updates == 2u);
    int idx100 = -1;
    int idx101 = -1;
    for (uint32_t i = 0u; i < 8u; ++i) {
        if (!entries[i].used) continue;
        if (entries[i].key.address == 100u) idx100 = (int)i;
        if (entries[i].key.address == 101u) idx101 = (int)i;
    }
    REQUIRE(idx100 >= 0);
    REQUIRE(idx101 >= 0);
    CHECK(entries[idx100].value == 10u);
    CHECK(entries[idx100].count == 1u);
    CHECK(entries[idx100].quality == NET_SNIFFER_QUALITY_OK);
    CHECK(entries[idx100].firstMs == 1020u);
    CHECK(entries[idx100].lastMs == 1020u);
    CHECK(entries[idx101].value == 11u);

    // Retransmitted response frame produces no duplicate observation/update.
    CHECK(netSnifferTcpFeedFrame(&table, respTcp.data(), respTcp.size(), 1030u,
                                 e2eTcpChunk, nullptr, &e2e));
    CHECK(obsCol.count == 2u);
    CHECK(store.updates == 2u);

    // Second transaction: same keys update last value/count but keep firstMs.
    std::vector<uint8_t> resp2Pdu = {0x03, 0x04, 0x00, 0x14, 0x00, 0x15};
    std::vector<uint8_t> req2 = makeMbapFrame(8u, 1u, reqPdu);
    std::vector<uint8_t> resp2 = makeMbapFrame(8u, 1u, resp2Pdu);
    uint32_t req2Seq = 101u + (uint32_t)req.size();
    uint32_t resp2Seq = 901u + (uint32_t)resp.size();
    std::vector<uint8_t> reqTcp2 = makeTcpFrame(cIp, sIp, 50000u, 502u, req2Seq,
                                                NET_SNIFFER_TCP_FLAG_ACK,
                                                req2.data(), req2.size());
    std::vector<uint8_t> respTcp2 = makeTcpFrame(sIp, cIp, 502u, 50000u, resp2Seq,
                                                 NET_SNIFFER_TCP_FLAG_ACK,
                                                 resp2.data(), resp2.size());
    CHECK(netSnifferTcpFeedFrame(&table, reqTcp2.data(), reqTcp2.size(), 2000u,
                                 e2eTcpChunk, nullptr, &e2e));
    CHECK(netSnifferTcpFeedFrame(&table, respTcp2.data(), respTcp2.size(), 2030u,
                                 e2eTcpChunk, nullptr, &e2e));
    CHECK(obsCol.count == 4u);
    CHECK(store.active == 2u);
    CHECK(entries[idx100].value == 20u);
    CHECK(entries[idx100].count == 2u);
    CHECK(entries[idx100].firstMs == 1020u);
    CHECK(entries[idx100].lastMs == 2030u);
    CHECK(entries[idx101].value == 21u);
}


// ---------------------------------------------------------------------------
// Phase 3 fixtures: inline TPKT/COTP/S7 frames + FINS detection.
// ---------------------------------------------------------------------------

static void pushVarUint(std::vector<uint8_t>& v, uint64_t val) {
    uint8_t tmp[10];
    int n = 0;
    do { tmp[n++] = (uint8_t)(val & 0x7Fu); val >>= 7; } while (val != 0u && n < 10);
    for (int i = n - 1; i >= 0; --i) {
        v.push_back((uint8_t)(tmp[i] | (i > 0 ? 0x80u : 0u)));
    }
}

static void pushBe16(std::vector<uint8_t>& v, uint16_t val) {
    v.push_back((uint8_t)((val >> 8) & 0xFFu));
    v.push_back((uint8_t)(val & 0xFFu));
}

static std::vector<uint8_t> makeS7Tpkt(const std::vector<uint8_t>& s7Pdu,
                                       uint8_t cotpType = 0xF0u,
                                       uint8_t eot = 0x80u) {
    std::vector<uint8_t> f;
    uint16_t total = (uint16_t)(4u + 3u + s7Pdu.size());
    f.push_back(0x03u);
    f.push_back(0x00u);
    pushBe16(f, total);
    if (cotpType == 0xF0u) {
        f.push_back(0x02u);
        f.push_back(0xF0u);
        f.push_back(eot);
    } else {
        f.push_back(0x11u);
        f.push_back(cotpType);
        f.push_back(0x00u);
    }
    f.insert(f.end(), s7Pdu.begin(), s7Pdu.end());
    return f;
}

static std::vector<uint8_t> makeS7Job(uint16_t pduRef,
                                      const std::vector<uint8_t>& param,
                                      const std::vector<uint8_t>& data) {
    std::vector<uint8_t> pdu;
    pdu.push_back(0x32u);
    pdu.push_back(0x01u);
    pdu.push_back(0x00u);
    pdu.push_back(0x00u);
    pushBe16(pdu, pduRef);
    pushBe16(pdu, (uint16_t)param.size());
    pushBe16(pdu, (uint16_t)data.size());
    pdu.insert(pdu.end(), param.begin(), param.end());
    pdu.insert(pdu.end(), data.begin(), data.end());
    return pdu;
}

static std::vector<uint8_t> makeS7AckData(uint16_t pduRef,
                                          const std::vector<uint8_t>& param,
                                          const std::vector<uint8_t>& data,
                                          uint8_t errorClass = 0u,
                                          uint8_t errorCode = 0u) {
    std::vector<uint8_t> pdu;
    pdu.push_back(0x32u);
    pdu.push_back(0x03u);
    pdu.push_back(0x00u);
    pdu.push_back(0x00u);
    pushBe16(pdu, pduRef);
    pushBe16(pdu, (uint16_t)param.size());
    pushBe16(pdu, (uint16_t)data.size());
    pdu.push_back(errorClass);
    pdu.push_back(errorCode);
    pdu.insert(pdu.end(), param.begin(), param.end());
    pdu.insert(pdu.end(), data.begin(), data.end());
    return pdu;
}

static std::vector<uint8_t> makeS7SetupParam(uint16_t pduLength) {
    std::vector<uint8_t> p;
    p.push_back(0xF0u);
    p.push_back(0x00u);
    p.push_back(0x00u);
    p.push_back(0x01u);
    p.push_back(0x00u);
    p.push_back(0x01u);
    pushBe16(p, pduLength);
    return p;
}

static std::vector<uint8_t> makeS7VarSpec(uint8_t area, uint16_t db,
                                          uint32_t byteOffset, uint8_t transport,
                                          uint16_t length) {
    std::vector<uint8_t> spec;
    spec.push_back(0x12u);
    spec.push_back(0x0Au);
    spec.push_back(0x10u);
    spec.push_back(transport);
    pushBe16(spec, length);
    pushBe16(spec, db);
    spec.push_back(area);
    uint32_t bits = byteOffset * 8u;
    spec.push_back((uint8_t)((bits >> 16) & 0xFFu));
    spec.push_back((uint8_t)((bits >> 8) & 0xFFu));
    spec.push_back((uint8_t)(bits & 0xFFu));
    return spec;
}

static std::vector<uint8_t> makeS7ReadParam(const std::vector<std::vector<uint8_t> >& specs) {
    std::vector<uint8_t> p;
    p.push_back(0x04u);
    p.push_back((uint8_t)specs.size());
    for (size_t i = 0; i < specs.size(); ++i) {
        p.insert(p.end(), specs[i].begin(), specs[i].end());
    }
    return p;
}

static std::vector<uint8_t> makeS7WriteParam(const std::vector<std::vector<uint8_t> >& specs) {
    std::vector<uint8_t> p;
    p.push_back(0x05u);
    p.push_back((uint8_t)specs.size());
    for (size_t i = 0; i < specs.size(); ++i) {
        p.insert(p.end(), specs[i].begin(), specs[i].end());
    }
    return p;
}

static void appendS7DataItem(std::vector<uint8_t>& data, uint8_t transport,
                             uint16_t bitsOrBytes, const std::vector<uint8_t>& payload,
                             uint8_t reserved = 0x00u) {
    data.push_back(reserved);
    data.push_back(transport);
    pushBe16(data, bitsOrBytes);
    data.insert(data.end(), payload.begin(), payload.end());
}

TEST_CASE("S7: COTP CR/CC skip, Setup Communication split TCP and correlation") {
    NetSnifferS7Ctx ctx;
    netSnifferS7CtxInit(&ctx);
    ObsCollector col;
    const uint32_t cIp = 0xC0A8010Au;
    const uint32_t sIp = 0xC0A80114u;
    NetSnifferTuple reqTuple = {cIp, sIp, 50000u, 102u};
    NetSnifferTuple respTuple = {sIp, cIp, 102u, 50000u};

    // COTP Connection Request (TPKT + CR): valid, consumed without S7 values.
    std::vector<uint8_t> cr = {0x03u, 0x00u, 0x00u, 0x16u, 0x11u, 0xE0u, 0x00u,
                               0x00u, 0x00u, 0x01u, 0x00u, 0xC1u, 0x02u, 0x01u,
                               0x00u, 0xC2u, 0x02u, 0x01u, 0x01u, 0xC0u, 0x01u,
                               0x0Au};
    netSnifferS7Feed(&ctx, &reqTuple, 0u, cr.data(), cr.size(), 1000u,
                     NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    CHECK(col.count == 0u);
    CHECK(ctx.cotpFrames == 1u);

    std::vector<uint8_t> setupParam = makeS7SetupParam(480u);
    std::vector<uint8_t> setupJob = makeS7Tpkt(makeS7Job(0u, setupParam, std::vector<uint8_t>()));
    netSnifferS7Feed(&ctx, &reqTuple, 0u, setupJob.data(), 5u, 1010u,
                     NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    netSnifferS7Feed(&ctx, &reqTuple, 0u, setupJob.data() + 5u, setupJob.size() - 5u,
                     1010u, NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    CHECK(col.count == 0u);
    CHECK(netSnifferS7FindPending(&ctx, 0u) >= 0);

    std::vector<uint8_t> setupAck = makeS7Tpkt(makeS7AckData(0u, setupParam,
                                                             std::vector<uint8_t>()));
    netSnifferS7Feed(&ctx, &respTuple, 1u, setupAck.data(), 3u, 1020u,
                     NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    CHECK(col.count == 0u);
    netSnifferS7Feed(&ctx, &respTuple, 1u, setupAck.data() + 3u, setupAck.size() - 3u,
                     1020u, NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    REQUIRE(col.count == 1u);
    CHECK(col.obs[0].protocol == NET_SNIFFER_PROTO_S7COMM);
    CHECK(col.obs[0].kind == NET_SNIFFER_OBS_S7_SETUP);
    CHECK(col.obs[0].functionCode == 0xF0u);
    CHECK(col.obs[0].transactionId == 0u);
    CHECK(col.obs[0].value32 == 480u);
    CHECK(col.obs[0].value == 480u);
    CHECK(col.obs[0].quality == NET_SNIFFER_QUALITY_OK);
    CHECK(col.obs[0].correlated == 1u);
    CHECK(col.obs[0].peerIp == sIp);
    CHECK(col.obs[0].peerPort == 102u);
    CHECK(col.obs[0].ms == 1020u);
    CHECK(ctx.setupFrames == 1u);
    CHECK(netSnifferS7FindPending(&ctx, 0u) == -1);
}

TEST_CASE("S7: Read Var multiple items, split TCP, resync partial and truncated") {
    NetSnifferS7Ctx ctx;
    netSnifferS7CtxInit(&ctx);
    ObsCollector col;
    const uint32_t cIp = 0xC0A8010Au;
    const uint32_t sIp = 0xC0A80114u;
    NetSnifferTuple reqTuple = {cIp, sIp, 50000u, 102u};
    NetSnifferTuple respTuple = {sIp, cIp, 102u, 50000u};

    std::vector<std::vector<uint8_t> > specs;
    specs.push_back(makeS7VarSpec(0x84u, 1u, 4u, 0x04u, 2u));
    specs.push_back(makeS7VarSpec(0x84u, 2u, 8u, 0x04u, 1u));
    std::vector<uint8_t> reqParam = makeS7ReadParam(specs);
    std::vector<uint8_t> reqFrame = makeS7Tpkt(makeS7Job(2u, reqParam, std::vector<uint8_t>()));
    netSnifferS7Feed(&ctx, &reqTuple, 0u, reqFrame.data(), 9u, 2000u,
                     NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    netSnifferS7Feed(&ctx, &reqTuple, 0u, reqFrame.data() + 9u, reqFrame.size() - 9u,
                     2000u, NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    CHECK(col.count == 0u);

    std::vector<uint8_t> respData;
    std::vector<uint8_t> payload0 = {0x12u, 0x34u, 0x56u, 0x78u};
    appendS7DataItem(respData, 0x04u, 0x0020u, payload0, 0xFFu);
    std::vector<uint8_t> payload1 = {0xABu, 0xCDu};
    appendS7DataItem(respData, 0x04u, 0x0010u, payload1, 0xFFu);
    std::vector<uint8_t> respParam = {0x04u, 0x02u};
    std::vector<uint8_t> respFrame = makeS7Tpkt(makeS7AckData(2u, respParam, respData));
    netSnifferS7Feed(&ctx, &respTuple, 1u, respFrame.data(), 12u, 2010u,
                     NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    CHECK(col.count == 0u);
    netSnifferS7Feed(&ctx, &respTuple, 1u, respFrame.data() + 12u,
                     respFrame.size() - 12u, 2010u, NET_SNIFFER_QUALITY_OK, 0u,
                     collectObs, &col);
    REQUIRE(col.count == 2u);
    CHECK(col.obs[0].kind == NET_SNIFFER_OBS_S7_READ_VAR);
    CHECK(col.obs[0].functionCode == 0x04u);
    CHECK(col.obs[0].transactionId == 2u);
    CHECK(col.obs[0].itemIndex == 0u);
    CHECK(col.obs[0].itemCount == 2u);
    CHECK(col.obs[0].area == 0x84u);
    CHECK(col.obs[0].dbNumber == 1u);
    CHECK(col.obs[0].offset == 4u);
    CHECK(col.obs[0].address == 4u);
    CHECK(col.obs[0].dataLength == 4u);
    CHECK(col.obs[0].value32 == 0x12345678u);
    CHECK(col.obs[0].value == 0x5678u);
    CHECK(col.obs[0].correlated == 1u);
    CHECK(col.obs[0].quality == NET_SNIFFER_QUALITY_OK);
    CHECK(col.obs[0].peerIp == sIp);
    CHECK(col.obs[0].peerPort == 102u);
    CHECK(col.obs[0].ms == 2010u);
    CHECK(col.obs[1].dbNumber == 2u);
    CHECK(col.obs[1].offset == 8u);
    CHECK(col.obs[1].dataLength == 2u);
    CHECK(col.obs[1].value32 == 0xABCDu);
    CHECK(col.obs[1].value == 0xABCDu);

    // Observed S7 keys carry area/DB/offset into the PSRAM-backed store logic.
    NetSnifferValueEntry storeEntries[4];
    NetSnifferStore store;
    netSnifferStoreInit(&store, storeEntries, 4u);
    CHECK(netSnifferStoreObserveEntry(&store, &col.obs[0]));
    CHECK(netSnifferStoreObserveEntry(&store, &col.obs[1]));
    CHECK(store.active == 2u);
    CHECK(storeEntries[0].key.protocol == NET_SNIFFER_PROTO_S7COMM);
    CHECK(storeEntries[0].key.area == 0x84u);
    CHECK(storeEntries[0].key.dbNumber == 1u);
    CHECK(storeEntries[0].key.offset == 4u);
    CHECK(storeEntries[0].value32 == 0x12345678u);

    // Resync after garbage before a valid response: partial quality, no fake value.
    std::vector<uint8_t> req3Param = makeS7ReadParam(
        std::vector<std::vector<uint8_t> >(1u, makeS7VarSpec(0x84u, 1u, 0u, 0x04u, 1u)));
    std::vector<uint8_t> req3 = makeS7Tpkt(makeS7Job(3u, req3Param, std::vector<uint8_t>()));
    netSnifferS7Feed(&ctx, &reqTuple, 0u, req3.data(), req3.size(), 2100u,
                     NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    std::vector<uint8_t> resp3Data;
    std::vector<uint8_t> payload3 = {0x00u, 0xFFu};
    appendS7DataItem(resp3Data, 0x04u, 0x0010u, payload3, 0xFFu);
    std::vector<uint8_t> resp3Param = {0x04u, 0x01u};
    std::vector<uint8_t> resp3 = makeS7Tpkt(makeS7AckData(3u, resp3Param, resp3Data));
    std::vector<uint8_t> garbage;
    garbage.push_back(0xAAu);
    garbage.push_back(0xBBu);
    garbage.push_back(0xCCu);
    garbage.insert(garbage.end(), resp3.begin(), resp3.end());
    std::vector<uint8_t> garbageOriginal = garbage;
    netSnifferS7Feed(&ctx, &respTuple, 1u, garbage.data(), garbage.size(), 2110u,
                     NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    CHECK(sameBytes(garbage, garbageOriginal));
    uint32_t obsAfterGarbage = col.count;
    REQUIRE(obsAfterGarbage == 3u);
    CHECK(ctx.resyncSkips == 3u);
    CHECK(col.obs[2].kind == NET_SNIFFER_OBS_S7_READ_VAR);
    CHECK(col.obs[2].value32 == 0x00FFu);
    CHECK(col.obs[2].quality == NET_SNIFFER_QUALITY_PARTIAL);
    CHECK(col.obs[2].correlated == 1u);

    // Truncated TPKT response prefix stays buffered without emitting values.
    std::vector<uint8_t> req4Param = makeS7ReadParam(
        std::vector<std::vector<uint8_t> >(1u, makeS7VarSpec(0x84u, 1u, 2u, 0x04u, 1u)));
    std::vector<uint8_t> req4 = makeS7Tpkt(makeS7Job(4u, req4Param, std::vector<uint8_t>()));
    netSnifferS7Feed(&ctx, &reqTuple, 0u, req4.data(), req4.size(), 2200u,
                     NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    std::vector<uint8_t> resp4Data;
    std::vector<uint8_t> payload4 = {0x7Au, 0xBCu};
    appendS7DataItem(resp4Data, 0x04u, 0x0010u, payload4, 0xFFu);
    std::vector<uint8_t> resp4Param = {0x04u, 0x01u};
    std::vector<uint8_t> resp4 = makeS7Tpkt(makeS7AckData(4u, resp4Param, resp4Data));
    netSnifferS7Feed(&ctx, &respTuple, 1u, resp4.data(), 8u, 2210u,
                     NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    CHECK(col.count == 3u);
    netSnifferS7Feed(&ctx, &respTuple, 1u, resp4.data() + 8u, resp4.size() - 8u,
                     2210u, NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    REQUIRE(col.count == 4u);
    CHECK(col.obs[3].offset == 2u);
    CHECK(col.obs[3].value32 == 0x7ABCu);
    CHECK(col.obs[3].quality == NET_SNIFFER_QUALITY_OK);
}

TEST_CASE("S7: Write Var multiple items, Ack success/error, item/header errors and malformed") {
    NetSnifferS7Ctx ctx;
    netSnifferS7CtxInit(&ctx);
    ObsCollector col;
    const uint32_t cIp = 0xC0A8010Au;
    const uint32_t sIp = 0xC0A80114u;
    NetSnifferTuple reqTuple = {cIp, sIp, 50000u, 102u};
    NetSnifferTuple respTuple = {sIp, cIp, 102u, 50000u};

    std::vector<std::vector<uint8_t> > specs;
    specs.push_back(makeS7VarSpec(0x84u, 1u, 0u, 0x04u, 2u));
    specs.push_back(makeS7VarSpec(0x84u, 2u, 10u, 0x04u, 1u));
    std::vector<uint8_t> writeParam = makeS7WriteParam(specs);
    std::vector<uint8_t> writeData;
    std::vector<uint8_t> w0 = {0x11u, 0x22u, 0x33u, 0x44u};
    appendS7DataItem(writeData, 0x04u, 0x0020u, w0, 0x00u);
    std::vector<uint8_t> w1 = {0xAAu, 0xBBu};
    appendS7DataItem(writeData, 0x04u, 0x0010u, w1, 0x00u);
    std::vector<uint8_t> writeJob = makeS7Tpkt(makeS7Job(10u, writeParam, writeData));
    netSnifferS7Feed(&ctx, &reqTuple, 0u, writeJob.data(), writeJob.size(), 3000u,
                     NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    REQUIRE(col.count == 2u);
    CHECK(col.obs[0].kind == NET_SNIFFER_OBS_S7_WRITE_VAR);
    CHECK(col.obs[0].functionCode == 0x05u);
    CHECK(col.obs[0].dbNumber == 1u);
    CHECK(col.obs[0].area == 0x84u);
    CHECK(col.obs[0].offset == 0u);
    CHECK(col.obs[0].value32 == 0x11223344u);
    CHECK(col.obs[0].itemIndex == 0u);
    CHECK(col.obs[0].itemCount == 2u);
    CHECK(col.obs[1].dbNumber == 2u);
    CHECK(col.obs[1].offset == 10u);
    CHECK(col.obs[1].value32 == 0xAABBu);
    CHECK(col.obs[1].itemIndex == 1u);

    std::vector<uint8_t> writeAckParam = {0x05u, 0x02u};
    std::vector<uint8_t> writeAckData = {0xFFu, 0xFFu};
    std::vector<uint8_t> writeAck = makeS7Tpkt(makeS7AckData(10u, writeAckParam, writeAckData));
    netSnifferS7Feed(&ctx, &respTuple, 1u, writeAck.data(), writeAck.size(), 3010u,
                     NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    CHECK(col.count == 2u);
    CHECK(netSnifferS7FindPending(&ctx, 10u) == -1);

    // Write Ack item error.
    std::vector<std::vector<uint8_t> > specOne;
    specOne.push_back(makeS7VarSpec(0x84u, 1u, 2u, 0x04u, 1u));
    std::vector<uint8_t> writeParam2 = makeS7WriteParam(specOne);
    std::vector<uint8_t> writeData2;
    std::vector<uint8_t> w2 = {0x55u, 0x66u};
    appendS7DataItem(writeData2, 0x04u, 0x0010u, w2, 0x00u);
    std::vector<uint8_t> writeJob2 = makeS7Tpkt(makeS7Job(11u, writeParam2, writeData2));
    netSnifferS7Feed(&ctx, &reqTuple, 0u, writeJob2.data(), writeJob2.size(), 3100u,
                     NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    REQUIRE(col.count == 3u);
    std::vector<uint8_t> writeAckParam2 = {0x05u, 0x01u};
    std::vector<uint8_t> writeAckData2 = {0x05u};
    std::vector<uint8_t> writeAck2 = makeS7Tpkt(makeS7AckData(11u, writeAckParam2, writeAckData2));
    netSnifferS7Feed(&ctx, &respTuple, 1u, writeAck2.data(), writeAck2.size(), 3110u,
                     NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    REQUIRE(col.count == 4u);
    CHECK(col.obs[3].kind == NET_SNIFFER_OBS_S7_ERROR);
    CHECK(col.obs[3].exceptionCode == 0x05u);
    CHECK(col.obs[3].functionCode == 0x05u);
    CHECK(col.obs[3].dbNumber == 1u);
    CHECK(col.obs[3].offset == 2u);
    CHECK(col.obs[3].itemIndex == 0u);
    CHECK(col.obs[3].correlated == 1u);

    // Read Ack one item error + one success.
    std::vector<uint8_t> readParam = makeS7ReadParam(specs);
    std::vector<uint8_t> readJob = makeS7Tpkt(makeS7Job(12u, readParam, std::vector<uint8_t>()));
    netSnifferS7Feed(&ctx, &reqTuple, 0u, readJob.data(), readJob.size(), 3200u,
                     NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    std::vector<uint8_t> readRespData;
    std::vector<uint8_t> errHeader = {0x0Au, 0x00u, 0x00u, 0x00u};
    readRespData.insert(readRespData.end(), errHeader.begin(), errHeader.end());
    std::vector<uint8_t> okPayload = {0x00u, 0x7Bu};
    appendS7DataItem(readRespData, 0x04u, 0x0010u, okPayload, 0xFFu);
    std::vector<uint8_t> readRespParam = {0x04u, 0x02u};
    std::vector<uint8_t> readResp = makeS7Tpkt(makeS7AckData(12u, readRespParam, readRespData));
    netSnifferS7Feed(&ctx, &respTuple, 1u, readResp.data(), readResp.size(), 3210u,
                     NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    REQUIRE(col.count == 6u);
    CHECK(col.obs[4].kind == NET_SNIFFER_OBS_S7_ERROR);
    CHECK(col.obs[4].exceptionCode == 0x0Au);
    CHECK(col.obs[4].itemIndex == 0u);
    CHECK(col.obs[4].dbNumber == 1u);
    CHECK(col.obs[4].offset == 0u);
    CHECK(col.obs[4].correlated == 1u);
    CHECK(col.obs[5].kind == NET_SNIFFER_OBS_S7_READ_VAR);
    CHECK(col.obs[5].itemIndex == 1u);
    CHECK(col.obs[5].dbNumber == 2u);
    CHECK(col.obs[5].offset == 10u);
    CHECK(col.obs[5].value32 == 0x007Bu);

    // Header error class/code: one error per pending item, no invented value.
    std::vector<uint8_t> setupPendingJob = makeS7Tpkt(makeS7Job(13u, std::vector<uint8_t>{0xF0u,0x00u,0x00u,0x01u,0x00u,0x01u,0x01u,0xE0u}, std::vector<uint8_t>()));
    netSnifferS7Feed(&ctx, &reqTuple, 0u, setupPendingJob.data(), setupPendingJob.size(), 3300u,
                     NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    std::vector<uint8_t> hdrErr = makeS7Tpkt(makeS7AckData(13u, std::vector<uint8_t>(), std::vector<uint8_t>(), 0x81u, 0x04u));
    netSnifferS7Feed(&ctx, &respTuple, 1u, hdrErr.data(), hdrErr.size(), 3310u,
                     NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    REQUIRE(col.count == 7u);
    CHECK(col.obs[6].kind == NET_SNIFFER_OBS_S7_ERROR);
    CHECK(col.obs[6].errorClass == 0x81u);
    CHECK(col.obs[6].exceptionCode == 0x04u);
    CHECK(col.obs[6].functionCode == 0xF0u);
    CHECK(col.obs[6].correlated == 1u);

    // Malformed response data length: no fake value, malformed counter rises.
    std::vector<uint8_t> readJob2 = makeS7Tpkt(makeS7Job(14u, readParam, std::vector<uint8_t>()));
    netSnifferS7Feed(&ctx, &reqTuple, 0u, readJob2.data(), readJob2.size(), 3400u,
                     NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    uint32_t malformedBefore = ctx.framesMalformed;
    std::vector<uint8_t> badRespData;
    std::vector<uint8_t> shortPayload = {0x12u, 0x34u};
    appendS7DataItem(badRespData, 0x04u, 0x0020u, shortPayload, 0xFFu);
    std::vector<uint8_t> badResp = makeS7Tpkt(makeS7AckData(14u, readRespParam, badRespData));
    netSnifferS7Feed(&ctx, &respTuple, 1u, badResp.data(), badResp.size(), 3410u,
                     NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    CHECK(col.count == 7u);
    CHECK(ctx.framesMalformed == malformedBefore + 1u);
}

static std::vector<uint8_t> makeFinsFrame(const std::vector<uint8_t>& inner) {
    std::vector<uint8_t> f = {'F', 'I', 'N', 'S'};
    const uint32_t bodyLen = (uint32_t)(8u + inner.size());
    f.push_back((uint8_t)(bodyLen >> 24)); f.push_back((uint8_t)(bodyLen >> 16));
    f.push_back((uint8_t)(bodyLen >> 8));  f.push_back((uint8_t)(bodyLen & 0xFFu));
    f.push_back(0); f.push_back(0); f.push_back(0); f.push_back(2); // FINS/TCP command
    f.push_back(0); f.push_back(0); f.push_back(0); f.push_back(0); // error
    f.insert(f.end(), inner.begin(), inner.end());
    return f;
}

static std::vector<uint8_t> makeFinsInner(bool response, uint8_t sid, uint16_t cmd,
                                          uint8_t area, uint16_t addr, uint8_t bit,
                                          uint16_t count,
                                          const std::vector<uint8_t>& tail) {
    std::vector<uint8_t> v;
    v.push_back(response ? 0xC0u : 0x80u);
    v.push_back(0x00u); v.push_back(0x02u); v.push_back(0x00u);
    v.push_back(0x14u); v.push_back(0x00u);
    v.push_back(0x0Au); v.push_back(0x00u); v.push_back(0x01u); v.push_back(sid);
    v.push_back((uint8_t)(cmd >> 8)); v.push_back((uint8_t)(cmd & 0xFFu));
    if (!response) {
        v.push_back(area);
        v.push_back((uint8_t)(addr >> 8)); v.push_back((uint8_t)(addr & 0xFFu));
        v.push_back(bit);
        v.push_back((uint8_t)(count >> 8)); v.push_back((uint8_t)(count & 0xFFu));
    } else {
        // response starts with end code in tail
    }
    v.insert(v.end(), tail.begin(), tail.end());
    return v;
}

TEST_CASE("FINS detection and parser: read/write memory area, correlation, split and error") {
    NetSnifferTuple finsTuple = {0xC0A8010Au, 0xC0A80114u, 50000u, 9600u};
    NetSnifferFinsDetection p = netSnifferFinsProbe(&finsTuple, nullptr, 0u);
    CHECK(p.detected == 1u);
    CHECK(p.unsupported == 0u);
    CHECK(p.matchedPort == 1u);
    CHECK(p.matchedHeader == 0u);
    CHECK(netSnifferProtoProbe(&finsTuple) == NET_SNIFFER_PROTO_FINS);

    NetSnifferTuple otherTuple = {0xC0A8010Au, 0xC0A80114u, 50000u, 50001u};
    std::vector<uint8_t> magic = asciiBytes("FINS");
    NetSnifferFinsDetection h = netSnifferFinsProbe(&otherTuple, magic.data(), magic.size());
    CHECK(h.detected == 1u);
    CHECK(h.matchedPort == 0u);
    CHECK(h.matchedHeader == 1u);
    CHECK(netSnifferProtoProbePrefix(&otherTuple, magic.data(), magic.size()) ==
          NET_SNIFFER_PROTO_FINS);
    NetSnifferFinsDetection none = netSnifferFinsProbe(&otherTuple, magic.data(), 3u);
    CHECK(none.detected == 0u);
    CHECK(netSnifferProtoProbePrefix(&otherTuple, magic.data(), 3u) ==
          NET_SNIFFER_PROTO_UNKNOWN);

    // Memory Area Read (0x0101): DM 0x82 addr 10 count 2 -> response words 100,200.
    NetSnifferFinsCtx ctx;
    netSnifferFinsCtxInit(&ctx);
    ObsCollector col;
    NetSnifferTuple reqTuple = {0xC0A8010Au, 0xC0A80114u, 50000u, 9600u};
    NetSnifferTuple respTuple = {0xC0A80114u, 0xC0A8010Au, 9600u, 50000u};
    std::vector<uint8_t> readReq = makeFinsFrame(
        makeFinsInner(false, 0x11u, NET_SNIFFER_FINS_CMD_READ, 0x82u, 10u, 0u, 2u, {}));
    std::vector<uint8_t> readTail = {0x00u, 0x00u, 0x00u, 0x64u, 0x00u, 0xC8u};
    std::vector<uint8_t> readResp = makeFinsFrame(
        makeFinsInner(true, 0x11u, NET_SNIFFER_FINS_CMD_READ, 0u, 0u, 0u, 0u, readTail));
    // Split request into two TCP chunks.
    netSnifferFinsFeed(&ctx, &reqTuple, 0u, readReq.data(), 10u, 1000u,
                       NET_SNIFFER_QUALITY_OK, collectObs, &col);
    CHECK(col.count == 0u);
    netSnifferFinsFeed(&ctx, &reqTuple, 0u, readReq.data() + 10u, readReq.size() - 10u,
                       1000u, NET_SNIFFER_QUALITY_OK, collectObs, &col);
    CHECK(col.count == 0u);
    netSnifferFinsFeed(&ctx, &respTuple, 1u, readResp.data(), readResp.size(), 1020u,
                       NET_SNIFFER_QUALITY_OK, collectObs, &col);
    REQUIRE(col.count == 2u);
    CHECK(col.obs[0].protocol == NET_SNIFFER_PROTO_FINS);
    CHECK(col.obs[0].kind == NET_SNIFFER_OBS_FINS_READ);
    CHECK(col.obs[0].area == 0x82u);
    CHECK(col.obs[0].address == 10u);
    CHECK(col.obs[0].value == 100u);
    CHECK(col.obs[1].address == 11u);
    CHECK(col.obs[1].value == 200u);
    CHECK(col.obs[1].peerIp == 0xC0A80114u);
    CHECK(col.obs[1].clientIp == 0xC0A8010Au);
    CHECK(col.obs[1].direction == 1u);

    // Memory Area Write (0x0102): request carries values 1,2 at DM 20.
    ObsCollector wcol;
    std::vector<uint8_t> writeTail = {0x00u, 0x01u, 0x00u, 0x02u};
    std::vector<uint8_t> writeReq = makeFinsFrame(
        makeFinsInner(false, 0x12u, NET_SNIFFER_FINS_CMD_WRITE, 0x82u, 20u, 0u, 2u, writeTail));
    netSnifferFinsFeed(&ctx, &reqTuple, 0u, writeReq.data(), writeReq.size(), 1100u,
                       NET_SNIFFER_QUALITY_OK, collectObs, &wcol);
    REQUIRE(wcol.count == 2u);
    CHECK(wcol.obs[0].kind == NET_SNIFFER_OBS_FINS_WRITE);
    CHECK(wcol.obs[0].address == 20u);
    CHECK(wcol.obs[0].value == 1u);
    CHECK(wcol.obs[1].address == 21u);
    CHECK(wcol.obs[1].value == 2u);

    // End-code error response emits FINS_ERROR with the correlated address.
    ObsCollector ecol;
    std::vector<uint8_t> errReq = makeFinsFrame(
        makeFinsInner(false, 0x13u, NET_SNIFFER_FINS_CMD_READ, 0x82u, 30u, 0u, 1u, {}));
    std::vector<uint8_t> errTail = {0x00u, 0x01u};
    std::vector<uint8_t> errResp = makeFinsFrame(
        makeFinsInner(true, 0x13u, NET_SNIFFER_FINS_CMD_READ, 0u, 0u, 0u, 0u, errTail));
    netSnifferFinsFeed(&ctx, &reqTuple, 0u, errReq.data(), errReq.size(), 1200u,
                       NET_SNIFFER_QUALITY_OK, collectObs, &ecol);
    netSnifferFinsFeed(&ctx, &respTuple, 1u, errResp.data(), errResp.size(), 1210u,
                       NET_SNIFFER_QUALITY_OK, collectObs, &ecol);
    REQUIRE(ecol.count == 1u);
    CHECK(ecol.obs[0].kind == NET_SNIFFER_OBS_FINS_ERROR);
    CHECK(ecol.obs[0].address == 30u);
    CHECK(ecol.obs[0].exceptionCode == 1u);

    // FINS/TCP node-address handshake is consumed without observations.
    std::vector<uint8_t> handshake = {'F','I','N','S', 0,0,0,12, 0,0,0,0, 0,0,0,0, 0,0,0,1};
    ObsCollector hcol;
    netSnifferFinsFeed(&ctx, &reqTuple, 0u, handshake.data(), handshake.size(), 1300u,
                       NET_SNIFFER_QUALITY_OK, collectObs, &hcol);
    CHECK(hcol.count == 0u);
    CHECK(ctx.frames >= 1u);
    CHECK(ctx.malformed == 0u);
    NetSnifferTuple s7Tuple = {0xC0A8010Au, 0xC0A80114u, 50000u, 102u};
    NetSnifferTuple mbTuple = {0xC0A8010Au, 0xC0A80114u, 50000u, 502u};
    CHECK(netSnifferProtoProbe(&s7Tuple) == NET_SNIFFER_PROTO_S7COMM);
    CHECK(netSnifferProtoProbe(&mbTuple) == NET_SNIFFER_PROTO_MODBUS_TCP);
}


// ---------------------------------------------------------------------------
// Phase 6: load/flood, invalid lengths, LRU eviction and truncation bounds.
// ---------------------------------------------------------------------------

TEST_CASE("Flood: ring drops count every overflow and resumes after drain") {
    NetSnifferRing ring;
    NetSnifferRingSlot slots[4];
    netSnifferRingInit(&ring, slots, 4u, 16u);
    uint32_t accepted = 0u;
    for (uint32_t i = 0u; i < 500u; ++i) {
        uint8_t payload[2];
        payload[0] = (uint8_t)(i & 0xFFu);
        payload[1] = (uint8_t)((i >> 8) & 0xFFu);
        if (netSnifferRingPush(&ring, payload, sizeof(payload), i)) accepted++;
    }
    CHECK(accepted == 4u);
    CHECK(ring.drops.load() == 496u);
    CHECK(netSnifferRingDepth(&ring) == 4u);
    for (uint32_t i = 0u; i < 4u; ++i) {
        const uint8_t* ptr = nullptr;
        size_t len = 0u;
        uint32_t ms = 0u;
        CHECK(netSnifferRingPeek(&ring, &ptr, &len, &ms));
        REQUIRE(ptr != nullptr);
        CHECK(len == 2u);
        CHECK(ms == i);
        CHECK(ptr[0] == (uint8_t)i);
        CHECK(netSnifferRingPop(&ring));
    }
    CHECK(netSnifferRingDepth(&ring) == 0u);

    // Queue still accepts after the flood/drain; oversize frames keep dropping.
    uint8_t ok[2] = {0x5Au, 0xA5u};
    CHECK(netSnifferRingPush(&ring, ok, sizeof(ok), 9000u));
    CHECK(ring.drops.load() == 496u);
    uint8_t oversize[17] = {0u};
    for (uint32_t i = 0u; i < 100u; ++i) {
        CHECK_FALSE(netSnifferRingPush(&ring, oversize, sizeof(oversize), 9100u + i));
    }
    CHECK(ring.drops.load() == 596u);
    CHECK(netSnifferRingDepth(&ring) == 1u);
    const uint8_t* ptr = nullptr;
    size_t len = 0u;
    uint32_t ms = 0u;
    CHECK(netSnifferRingPeek(&ring, &ptr, &len, &ms));
    REQUIRE(ptr != nullptr);
    CHECK(ptr[0] == 0x5Au);
    CHECK(netSnifferRingPop(&ring));
    CHECK(netSnifferRingDepth(&ring) == 0u);
}

TEST_CASE("Flood: TCP flow table caps at capacity, evicts LRU and keeps serving") {
    NetSnifferTcpFlow flows[4];
    NetSnifferTcpTable table;
    netSnifferTcpTableInit(&table, flows, 4u);
    ChunkCollector col;
    const uint32_t serverIp = 0xC0A80114u;
    const uint16_t serverPort = 502u;

    for (uint32_t i = 0u; i < 4u; ++i) {
        uint32_t clientIp = 0x0A000001u + i;
        std::vector<uint8_t> syn = makeTcpFrame(clientIp, serverIp,
                                                (uint16_t)(40000u + i), serverPort,
                                                100u, NET_SNIFFER_TCP_FLAG_SYN,
                                                nullptr, 0u);
        CHECK(netSnifferTcpFeedFrame(&table, syn.data(), syn.size(),
                                     1000u + i * 10u, collectTcpChunk,
                                     collectTcpReset, &col));
    }
    CHECK(table.active == 4u);
    CHECK(table.created == 4u);
    CHECK(table.expired == 0u);

    // Touch flow 0 so it becomes the most recently used; flow 1 is now LRU.
    std::vector<uint8_t> touch0 = makeTcpFrame(0x0A000001u, serverIp, 40000u,
                                               serverPort, 200u,
                                               NET_SNIFFER_TCP_FLAG_SYN,
                                               nullptr, 0u);
    CHECK(netSnifferTcpFeedFrame(&table, touch0.data(), touch0.size(), 2000u,
                                 collectTcpChunk, collectTcpReset, &col));
    CHECK(table.active == 4u);
    CHECK(table.created == 4u);
    CHECK(table.expired == 0u);

    std::vector<uint8_t> fifth = makeTcpFrame(0x0A000010u, serverIp, 40010u,
                                              serverPort, 300u,
                                              NET_SNIFFER_TCP_FLAG_SYN,
                                              nullptr, 0u);
    CHECK(netSnifferTcpFeedFrame(&table, fifth.data(), fifth.size(), 2010u,
                                 collectTcpChunk, collectTcpReset, &col));
    CHECK(table.active == 4u);
    CHECK(table.created == 5u);
    CHECK(table.expired == 1u);

    NetSnifferTcpSegment seg;
    uint8_t dir = 0u;
    std::vector<uint8_t> syn1 = makeTcpFrame(0x0A000002u, serverIp, 40001u,
                                             serverPort, 100u,
                                             NET_SNIFFER_TCP_FLAG_SYN,
                                             nullptr, 0u);
    REQUIRE(netSnifferTcpParseFrame(syn1.data(), syn1.size(), &seg));
    CHECK(netSnifferTcpSeenFlowSlot(flows, 4u, &seg, &dir) == -1);
    std::vector<uint8_t> syn0 = makeTcpFrame(0x0A000001u, serverIp, 40000u,
                                             serverPort, 100u,
                                             NET_SNIFFER_TCP_FLAG_SYN,
                                             nullptr, 0u);
    REQUIRE(netSnifferTcpParseFrame(syn0.data(), syn0.size(), &seg));
    CHECK(netSnifferTcpSeenFlowSlot(flows, 4u, &seg, &dir) >= 0);

    // Sustained new-flow flood: active stays capped and every eviction counts.
    for (uint32_t k = 0u; k < 200u; ++k) {
        uint32_t clientIp = 0x0A001000u + k;
        std::vector<uint8_t> syn = makeTcpFrame(clientIp, serverIp,
                                                (uint16_t)(41000u + (k % 1000u)),
                                                serverPort, 400u + k,
                                                NET_SNIFFER_TCP_FLAG_SYN,
                                                nullptr, 0u);
        CHECK(netSnifferTcpFeedFrame(&table, syn.data(), syn.size(),
                                     3000u + k, collectTcpChunk,
                                     collectTcpReset, &col));
    }
    CHECK(table.active == 4u);
    CHECK(table.created == 205u);
    CHECK(table.expired == 201u);
    uint32_t usedSlots = 0u;
    for (uint32_t i = 0u; i < 4u; ++i) {
        if (flows[i].used) usedSlots++;
    }
    CHECK(usedSlots == 4u);
}

TEST_CASE("Flood: store LRU eviction/expiry bounded under many observations") {
    NetSnifferValueEntry entries[8];
    NetSnifferStore store;
    netSnifferStoreInit(&store, entries, 8u);
    NetSnifferObservation obs;
    memset(&obs, 0, sizeof(obs));
    obs.protocol = NET_SNIFFER_PROTO_MODBUS_TCP;
    obs.peerIp = 0xC0A80114u;
    obs.peerPort = 502u;
    obs.unitId = 1u;
    obs.functionCode = 3u;
    obs.kind = NET_SNIFFER_OBS_READ_HOLDING_REGISTERS;
    obs.quality = NET_SNIFFER_QUALITY_OK;
    for (uint32_t i = 0u; i < 2000u; ++i) {
        obs.address = (uint16_t)(i % 12u);
        obs.kind = ((i & 1u) == 0u) ? NET_SNIFFER_OBS_READ_HOLDING_REGISTERS
                                    : NET_SNIFFER_OBS_WRITE_SINGLE_REGISTER;
        obs.value = (uint16_t)i;
        obs.value32 = i;
        obs.ms = 1000u + i;
        CHECK(netSnifferStoreObserveEntry(&store, &obs));
    }
    CHECK(store.active == 8u);
    CHECK(store.updates == 2000u);
    CHECK(store.evictions > 0u);
    uint32_t removed = netSnifferStoreAge(&store, 1000u + 1999u + NET_SNIFFER_STORE_TTL_MS,
                                          NET_SNIFFER_STORE_TTL_MS);
    CHECK(removed == 8u);
    CHECK(store.active == 0u);
    CHECK(store.expires == 8u);
}

TEST_CASE("Flood: invalid MBAP lengths/garbage resync and valid traffic continues") {
    NetSnifferModbusCtx ctx;
    netSnifferModbusCtxInit(&ctx);
    ObsCollector col;
    const uint32_t cIp = 0xC0A8010Au;
    const uint32_t sIp = 0xC0A80114u;
    NetSnifferTuple reqTuple = {cIp, sIp, 50000u, 502u};
    NetSnifferTuple respTuple = {sIp, cIp, 502u, 50000u};

    std::vector<uint8_t> garbage(512u, 0xAAu);
    netSnifferModbusFeed(&ctx, &reqTuple, 0u, garbage.data(), garbage.size(), 4000u,
                         NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    CHECK(col.count == 0u);
    CHECK(ctx.resyncSkips >= 500u);
    CHECK(ctx.dir[0].len <= NET_SNIFFER_MODBUS_FRAME_MAX);

    // MBAP length 0 (< unit+fc) and 255 (> 6+254 byte frame cap) are rejected.
    std::vector<uint8_t> badLen0 = {0x00u, 0x01u, 0x00u, 0x00u, 0x00u, 0x00u, 0x01u};
    std::vector<uint8_t> badLenBig = {0x00u, 0x02u, 0x00u, 0x00u, 0x00u, 0xFFu, 0x01u};
    netSnifferModbusFeed(&ctx, &reqTuple, 0u, badLen0.data(), badLen0.size(), 4010u,
                         NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    netSnifferModbusFeed(&ctx, &reqTuple, 0u, badLenBig.data(), badLenBig.size(), 4020u,
                         NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    CHECK(col.count == 0u);
    CHECK(ctx.resyncSkips >= 510u);

    // After the garbage/length floods a valid split request+response still parses.
    std::vector<uint8_t> reqPdu = {0x03u, 0x00u, 0x64u, 0x00u, 0x02u};
    std::vector<uint8_t> respPdu = {0x03u, 0x04u, 0x00u, 0x63u, 0x00u, 0x64u};
    std::vector<uint8_t> req = makeMbapFrame(90u, 1u, reqPdu);
    std::vector<uint8_t> resp = makeMbapFrame(90u, 1u, respPdu);
    netSnifferModbusFeed(&ctx, &reqTuple, 0u, req.data(), 3u, 4100u,
                         NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    netSnifferModbusFeed(&ctx, &reqTuple, 0u, req.data() + 3u, 4u, 4100u,
                         NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    netSnifferModbusFeed(&ctx, &reqTuple, 0u, req.data() + 7u, req.size() - 7u, 4100u,
                         NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    netSnifferModbusFeed(&ctx, &respTuple, 1u, resp.data(), 6u, 4110u,
                         NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    netSnifferModbusFeed(&ctx, &respTuple, 1u, resp.data() + 6u, resp.size() - 6u,
                         4110u, NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    REQUIRE(col.count == 2u);
    CHECK(col.obs[0].address == 100u);
    CHECK(col.obs[0].value == 0x0063u);
    CHECK(col.obs[1].address == 101u);
    CHECK(col.obs[1].value == 0x0064u);

    // Direct malformed handleFrame lengths count and emit no values.
    NetSnifferModbusCtx malformedCtx;
    netSnifferModbusCtxInit(&malformedCtx);
    ObsCollector malformedCol;
    uint8_t badFrame[10] = {0x00u, 0x01u, 0x00u, 0x00u, 0x00u, 0x00u, 0x01u,
                            0x03u, 0x00u, 0x00u};
    netSnifferModbusHandleFrame(&malformedCtx, &reqTuple, 0u,
                                NET_SNIFFER_QUALITY_OK, 4200u, badFrame,
                                sizeof(badFrame), collectObs, &malformedCol);
    CHECK(malformedCol.count == 0u);
    CHECK(malformedCtx.framesMalformed == 1u);
}

TEST_CASE("Flood: invalid TPKT lengths/garbage resync and S7 continues") {
    NetSnifferS7Ctx ctx;
    netSnifferS7CtxInit(&ctx);
    ObsCollector col;
    const uint32_t cIp = 0xC0A8010Au;
    const uint32_t sIp = 0xC0A80114u;
    NetSnifferTuple reqTuple = {cIp, sIp, 50000u, 102u};
    NetSnifferTuple respTuple = {sIp, cIp, 102u, 50000u};

    std::vector<uint8_t> garbage(512u, 0x55u);
    netSnifferS7Feed(&ctx, &reqTuple, 0u, garbage.data(), garbage.size(), 5000u,
                     NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    CHECK(col.count == 0u);
    CHECK(ctx.resyncSkips >= 500u);
    CHECK(ctx.dir[0].len <= NET_SNIFFER_S7_FRAME_MAX);

    std::vector<uint8_t> badVer = {0x02u, 0x00u, 0x00u, 0x20u, 0x02u, 0xF0u, 0x80u};
    std::vector<uint8_t> badSmall = {0x03u, 0x00u, 0x00u, 0x06u, 0x02u, 0xF0u, 0x80u};
    std::vector<uint8_t> badBig = {0x03u, 0x00u, 0x04u, 0x01u, 0x02u, 0xF0u, 0x80u};
    netSnifferS7Feed(&ctx, &reqTuple, 0u, badVer.data(), badVer.size(), 5010u,
                     NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    netSnifferS7Feed(&ctx, &reqTuple, 0u, badSmall.data(), badSmall.size(), 5011u,
                     NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    netSnifferS7Feed(&ctx, &reqTuple, 0u, badBig.data(), badBig.size(), 5012u,
                     NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    CHECK(col.count == 0u);
    CHECK(ctx.resyncSkips >= 510u);

    // Many malformed S7 PDUs inside valid TPKT envelopes count and emit nothing.
    std::vector<uint8_t> badS7;
    badS7.push_back(0x99u);
    for (uint32_t i = 0u; i < 9u; ++i) badS7.push_back(0x00u);
    std::vector<uint8_t> badS7Tpkt = makeS7Tpkt(badS7);
    for (uint32_t i = 0u; i < 200u; ++i) {
        netSnifferS7Feed(&ctx, &reqTuple, 0u, badS7Tpkt.data(), badS7Tpkt.size(),
                         5100u + i, NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    }
    CHECK(col.count == 0u);
    CHECK(ctx.framesMalformed >= 200u);

    // Truncated TPKT prefix is buffered without values; remaining bytes complete it.
    std::vector<uint8_t> setupParam = makeS7SetupParam(480u);
    std::vector<uint8_t> setupJob = makeS7Tpkt(makeS7Job(50u, setupParam,
                                                         std::vector<uint8_t>()));
    netSnifferS7Feed(&ctx, &reqTuple, 0u, setupJob.data(), setupJob.size() / 2u,
                     5200u, NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    CHECK(col.count == 0u);
    CHECK(netSnifferS7FindPending(&ctx, 50u) == -1);
    netSnifferS7Feed(&ctx, &reqTuple, 0u, setupJob.data() + setupJob.size() / 2u,
                     setupJob.size() - setupJob.size() / 2u, 5200u,
                     NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    CHECK(netSnifferS7FindPending(&ctx, 50u) >= 0);
    std::vector<uint8_t> setupAck = makeS7Tpkt(makeS7AckData(50u, setupParam,
                                                             std::vector<uint8_t>()));
    netSnifferS7Feed(&ctx, &respTuple, 1u, setupAck.data(), setupAck.size(), 5210u,
                     NET_SNIFFER_QUALITY_OK, 0u, collectObs, &col);
    REQUIRE(col.count == 1u);
    CHECK(col.obs[0].kind == NET_SNIFFER_OBS_S7_SETUP);
    CHECK(col.obs[0].value32 == 480u);
}


// ---------------------------------------------------------------------------
// CSV match rules: match by protocol + DB/offset or address, never by value.
// ---------------------------------------------------------------------------

TEST_CASE("Match rules select by protocol/address and scale, never by value") {
    CHECK(NET_SNIFFER_MATCH_RULES_MAX == 32u);
    NetSnifferMatchRule s7 = {};
    s7.protocol = NET_SNIFFER_PROTO_S7COMM;
    s7.db = 14000u;
    s7.addr = 0u;
    snprintf(s7.label, sizeof(s7.label), "temp");
    snprintf(s7.unit, sizeof(s7.unit), "C");
    s7.scale = 0.1f;
    s7.bias = 0.0f;

    NetSnifferObservation obs = {};
    obs.protocol = NET_SNIFFER_PROTO_S7COMM;
    obs.kind = NET_SNIFFER_OBS_S7_READ_VAR;
    obs.dbNumber = 14000u;
    obs.offset = 0u;
    obs.address = 0u;
    obs.dataLength = 2u;
    obs.quality = NET_SNIFFER_QUALITY_OK;
    obs.value = 140u;          // raw 140 * 0.1 = 14.0
    obs.value32 = 140u;
    CHECK(netSnifferRuleMatches(&s7, &obs));
    CHECK(netSnifferRuleScaledValue(&s7, &obs) == doctest::Approx(14.0));
    CHECK(s7.label[0] == 't');
    CHECK(s7.label[1] == 'e');
    CHECK(s7.label[2] == 'm');
    CHECK(s7.label[3] == 'p');

    // Same protocol/DB/offset with any other value still matches (value is not a key).
    obs.value = 999u;
    obs.value32 = 999u;
    CHECK(netSnifferRuleMatches(&s7, &obs));
    CHECK(netSnifferRuleScaledValue(&s7, &obs) == doctest::Approx(99.9));

    // Different DB, offset, protocol or non-quality/non-value observations do not match.
    obs.dbNumber = 14001u;
    CHECK_FALSE(netSnifferRuleMatches(&s7, &obs));
    obs.dbNumber = 14000u;
    obs.offset = 2u;
    CHECK_FALSE(netSnifferRuleMatches(&s7, &obs));
    obs.offset = 0u;
    obs.protocol = NET_SNIFFER_PROTO_MODBUS_TCP;
    obs.kind = NET_SNIFFER_OBS_READ_HOLDING_REGISTERS;
    obs.address = 0u;
    CHECK_FALSE(netSnifferRuleMatches(&s7, &obs));

    obs.protocol = NET_SNIFFER_PROTO_S7COMM;
    obs.kind = NET_SNIFFER_OBS_S7_SETUP;
    CHECK_FALSE(netSnifferRuleMatches(&s7, &obs));
    obs.kind = NET_SNIFFER_OBS_S7_READ_VAR;
    obs.quality = NET_SNIFFER_QUALITY_PARTIAL;
    // Mid-stream capture (no SYN) still carries valid decoded frames.
    CHECK(netSnifferRuleMatches(&s7, &obs));
    obs.quality = NET_SNIFFER_QUALITY_DESYNCED;
    CHECK_FALSE(netSnifferRuleMatches(&s7, &obs));
    obs.quality = NET_SNIFFER_QUALITY_OK;

    // Optional peer/unit/area narrow the same protocol+address match, still value-free.
    s7.peerIp = netSnifferParseIpv4("192.168.1.33");
    s7.unitId = 2u;
    s7.area = 0x84u;
    NetSnifferObservation sn = {};
    sn.protocol = NET_SNIFFER_PROTO_S7COMM;
    sn.kind = NET_SNIFFER_OBS_S7_READ_VAR;
    sn.dbNumber = 14000u;
    sn.offset = 0u;
    sn.area = 0x84u;
    sn.unitId = 2u;
    sn.peerIp = netSnifferParseIpv4("192.168.1.33");
    sn.dataLength = 2u;
    sn.quality = NET_SNIFFER_QUALITY_OK;
    sn.value = 140u; sn.value32 = 140u;
    CHECK(netSnifferRuleMatches(&s7, &sn));
    CHECK(netSnifferRuleScaledValue(&s7, &sn) == doctest::Approx(14.0));
    sn.peerIp = netSnifferParseIpv4("192.168.1.34");
    CHECK_FALSE(netSnifferRuleMatches(&s7, &sn));
    sn.peerIp = netSnifferParseIpv4("192.168.1.33");
    sn.unitId = 3u;
    CHECK_FALSE(netSnifferRuleMatches(&s7, &sn));
    sn.unitId = 2u;
    sn.area = 0x83u;
    CHECK_FALSE(netSnifferRuleMatches(&s7, &sn));
    sn.area = 0x84u;
    sn.value = 500u; sn.value32 = 500u;
    CHECK(netSnifferRuleMatches(&s7, &sn));

    // S7 offset unit: word index addr*2 vs raw byte offset.
    NetSnifferMatchRule s7w = s7;
    s7w.addr = 2u;
    s7w.addrWord = 1u;
    sn.offset = 4u;
    CHECK(netSnifferRuleMatches(&s7w, &sn));
    sn.offset = 2u;
    CHECK_FALSE(netSnifferRuleMatches(&s7w, &sn));
    s7w.addrWord = 0u;
    CHECK(netSnifferRuleMatches(&s7w, &sn));
    s7w.addr = 2u;
    s7w.addrWord = 0u;
    sn.offset = 2u;
    CHECK(netSnifferRuleMatches(&s7w, &sn));
    CHECK(netSnifferParseIpv4("") == 0u);
    CHECK(netSnifferParseIpv4("bad") == 0u);
    CHECK(netSnifferParseIpv4("10.0.0.1") == 0x0A000001u);

    // Modbus rule: protocol + register address; ignores DB and received value.
    NetSnifferMatchRule mb = {};
    mb.protocol = NET_SNIFFER_PROTO_MODBUS_TCP;
    mb.db = 0u;
    mb.addr = 100u;
    snprintf(mb.label, sizeof(mb.label), "pressure");
    mb.scale = 2.0f;
    mb.bias = 1.5f;
    NetSnifferObservation mo = {};
    mo.protocol = NET_SNIFFER_PROTO_MODBUS_TCP;
    mo.kind = NET_SNIFFER_OBS_READ_HOLDING_REGISTERS;
    mo.address = 100u;
    mo.dataLength = 2u;
    mo.quality = NET_SNIFFER_QUALITY_OK;
    mo.value = 5u;
    mo.value32 = 5u;
    CHECK(netSnifferRuleMatches(&mb, &mo));
    CHECK(netSnifferRuleScaledValue(&mb, &mo) == doctest::Approx(11.5));
    mo.value = 42u;
    mo.value32 = 42u;
    CHECK(netSnifferRuleMatches(&mb, &mo));
    CHECK(netSnifferRuleScaledValue(&mb, &mo) == doctest::Approx(85.5));
    mo.address = 101u;
    CHECK_FALSE(netSnifferRuleMatches(&mb, &mo));
}


// ---------------------------------------------------------------------------
// Symbol dictionary decoding (S7 / Modbus / Omron) — value decoding only.
// ---------------------------------------------------------------------------

TEST_CASE("Symbol dictionary decodes types/scales and matches by protocol address") {
    NetSnifferSymbol sym = {};
    sym.protocol = NET_SNIFFER_PROTO_S7COMM;
    sym.db = 14000u;
    sym.addr = 2u;            // word index -> byte offset 4
    sym.addrWord = 1u;
    sym.area = 0x84u;
    sym.type = NET_SNIFFER_SYM_FLOAT32;
    snprintf(sym.name, sizeof(sym.name), "temp");
    snprintf(sym.unit, sizeof(sym.unit), "C");
    sym.scale = 1.0f;
    sym.bias = 0.0f;

    // 14.5f = 0x41680000
    CHECK(netSnifferSymDecode(NET_SNIFFER_SYM_FLOAT32, 0x41680000u, 4u) == doctest::Approx(14.5));
    CHECK(netSnifferSymDecode(NET_SNIFFER_SYM_INT16, 0xFFFFu, 2u) == doctest::Approx(-1.0));
    CHECK(netSnifferSymDecode(NET_SNIFFER_SYM_UINT16, 0xFFFFu, 2u) == doctest::Approx(65535.0));
    CHECK(netSnifferSymDecode(NET_SNIFFER_SYM_INT32, 0xFFFFFFFFu, 4u) == doctest::Approx(-1.0));
    CHECK(netSnifferSymDecode(NET_SNIFFER_SYM_BOOL, 5u, 1u) == doctest::Approx(1.0));
    CHECK(netSnifferSymDecode(NET_SNIFFER_SYM_BYTE, 0x1FFu, 1u) == doctest::Approx(255.0));
    CHECK(netSnifferSymScaledValue(&sym, 0x41680000u, 4u) == doctest::Approx(14.5));
    sym.scale = 2.0f; sym.bias = 0.5f;
    CHECK(netSnifferSymScaledValue(&sym, 0x41680000u, 4u) == doctest::Approx(29.5));
    CHECK(strcmp(netSnifferSymTypeName(NET_SNIFFER_SYM_FLOAT32), "REAL") == 0);
    CHECK(netSnifferSymTypeFromName("DINT") == NET_SNIFFER_SYM_INT32);
    CHECK(netSnifferSymTypeFromName("word") == NET_SNIFFER_SYM_UNKNOWN);

    CHECK(netSnifferSymbolMatchesObs(&sym, 0xC0A80121u, NET_SNIFFER_PROTO_S7COMM, 1u,
                                     0x84u, 14000u, 4u, 4u));
    CHECK_FALSE(netSnifferSymbolMatchesObs(&sym, 0xC0A80121u, NET_SNIFFER_PROTO_S7COMM, 1u,
                                          0x83u, 14000u, 4u, 4u));
    CHECK_FALSE(netSnifferSymbolMatchesObs(&sym, 0xC0A80121u, NET_SNIFFER_PROTO_S7COMM, 1u,
                                          0x84u, 14001u, 4u, 4u));
    CHECK_FALSE(netSnifferSymbolMatchesObs(&sym, 0xC0A80121u, NET_SNIFFER_PROTO_S7COMM, 1u,
                                          0x84u, 14000u, 6u, 6u));

    // Modbus symbol: unit id optional, address match only.
    NetSnifferSymbol mb = {};
    mb.protocol = NET_SNIFFER_PROTO_MODBUS_TCP;
    mb.addr = 100u;
    mb.type = NET_SNIFFER_SYM_INT16;
    snprintf(mb.name, sizeof(mb.name), "pressure");
    CHECK(netSnifferSymbolMatchesObs(&mb, 0u, NET_SNIFFER_PROTO_MODBUS_TCP, 1u, 0u, 0u, 0u, 100u));
    CHECK(netSnifferSymbolMatchesObs(&mb, 0u, NET_SNIFFER_PROTO_MODBUS_TCP, 7u, 0u, 0u, 0u, 100u));
    CHECK_FALSE(netSnifferSymbolMatchesObs(&mb, 0u, NET_SNIFFER_PROTO_MODBUS_TCP, 1u, 0u, 0u, 0u, 101u));
    mb.unitId = 7u;
    CHECK_FALSE(netSnifferSymbolMatchesObs(&mb, 0u, NET_SNIFFER_PROTO_MODBUS_TCP, 1u, 0u, 0u, 0u, 100u));
    CHECK(netSnifferSymbolMatchesObs(&mb, 0u, NET_SNIFFER_PROTO_MODBUS_TCP, 7u, 0u, 0u, 0u, 100u));

    // Omron/FINS dictionary entry preloaded for the FINS parser.
    NetSnifferSymbol om = {};
    om.protocol = NET_SNIFFER_PROTO_FINS;
    om.area = 0x82u;
    om.addr = 10u;
    om.type = NET_SNIFFER_SYM_UINT16;
    snprintf(om.name, sizeof(om.name), "dm10");
    CHECK(netSnifferSymbolMatchesObs(&om, 0u, NET_SNIFFER_PROTO_FINS, 0u, 0x82u, 0u, 10u, 10u));
    CHECK_FALSE(netSnifferSymbolMatchesObs(&om, 0u, NET_SNIFFER_PROTO_FINS, 0u, 0x83u, 0u, 10u, 10u));
    CHECK_FALSE(netSnifferSymbolMatchesObs(&om, 0u, NET_SNIFFER_PROTO_FINS, 0u, 0x82u, 0u, 11u, 11u));
}


TEST_CASE("Traffic sides, direction rules and endpoint dictionary") {
    NetSnifferTuple req = {0xC0A80114u, 0xC0A80121u, 51000u, 502u};
    CHECK(!netSnifferProtoFromServer(&req));
    CHECK(netSnifferProtoPeerIp(&req) == 0xC0A80121u);
    CHECK(netSnifferProtoPeerPort(&req) == 502u);
    CHECK(netSnifferProtoClientIp(&req) == 0xC0A80114u);
    CHECK(netSnifferProtoClientPort(&req) == 51000u);
    NetSnifferObservation o = {};
    netSnifferProtoFillSides(&o, &req);
    CHECK(o.peerIp == 0xC0A80121u);
    CHECK(o.clientIp == 0xC0A80114u);
    CHECK(o.peerPort == 502u);
    CHECK(o.clientPort == 51000u);
    CHECK(o.direction == 0u);
    NetSnifferTuple resp = {0xC0A80121u, 0xC0A80114u, 502u, 51000u};
    CHECK(netSnifferProtoFromServer(&resp));
    netSnifferProtoFillSides(&o, &resp);
    CHECK(o.direction == 1u);
    CHECK(o.clientIp == 0xC0A80114u);
    CHECK(o.clientPort == 51000u);

    NetSnifferMatchRule rule = {};
    rule.protocol = NET_SNIFFER_PROTO_MODBUS_TCP;
    rule.addr = 100u;
    NetSnifferObservation obs = {};
    obs.protocol = NET_SNIFFER_PROTO_MODBUS_TCP;
    obs.kind = NET_SNIFFER_OBS_READ_HOLDING_REGISTERS;
    obs.quality = NET_SNIFFER_QUALITY_OK;
    obs.address = 100u;
    obs.direction = 0u;
    CHECK(netSnifferRuleMatches(&rule, &obs));
    rule.direction = 1u; // requests only
    CHECK(netSnifferRuleMatches(&rule, &obs));
    obs.direction = 1u;
    CHECK_FALSE(netSnifferRuleMatches(&rule, &obs));
    rule.direction = 2u; // responses only
    CHECK(netSnifferRuleMatches(&rule, &obs));
    obs.direction = 0u;
    CHECK_FALSE(netSnifferRuleMatches(&rule, &obs));

    NetSnifferEndpoint eps[2] = {};
    eps[0].ip = 0xC0A80121u; eps[0].role = NET_SNIFFER_ROLE_PLC;
    snprintf(eps[0].name, sizeof(eps[0].name), "PLC1");
    eps[1].ip = 0xC0A80114u; eps[1].role = NET_SNIFFER_ROLE_HMI;
    snprintf(eps[1].name, sizeof(eps[1].name), "HMI1");
    const NetSnifferEndpoint* found = netSnifferEndpointFind(eps, 2u, 0xC0A80114u);
    REQUIRE(found != nullptr);
    CHECK(strcmp(found->name, "HMI1") == 0);
    CHECK(strcmp(netSnifferRoleTag(found->role), "HMI") == 0);
    CHECK(netSnifferEndpointFind(eps, 2u, 0x0A000001u) == nullptr);
}

TEST_CASE("Store query filters by client/server/direction") {
    NetSnifferValueEntry entries[4];
    NetSnifferStore store;
    netSnifferStoreInit(&store, entries, 4u);
    NetSnifferObservation o = {};
    o.protocol = NET_SNIFFER_PROTO_MODBUS_TCP;
    o.kind = NET_SNIFFER_OBS_READ_HOLDING_REGISTERS;
    o.quality = NET_SNIFFER_QUALITY_OK;
    o.peerIp = 0xC0A80121u; o.peerPort = 502u;
    o.clientIp = 0xC0A80114u; o.clientPort = 51000u;
    o.unitId = 1u; o.functionCode = 3u; o.address = 10u;
    o.direction = 0u; o.ms = 1000u;
    netSnifferStoreObserveEntry(&store, &o);
    o.clientIp = 0xC0A80115u; o.clientPort = 51001u; o.direction = 1u; o.ms = 1100u;
    netSnifferStoreObserveEntry(&store, &o);
    NetSnifferValueEntry out[4];
    uint32_t total = 0u;
    uint32_t n = netSnifferStoreQueryFiltered(&store, 1u, 0xC0A80114u, 0u, 0u, -1,
                                             0u, 4u, out, 4u, &total);
    CHECK(n == 1u);
    CHECK(total == 1u);
    CHECK(out[0].key.direction == 0u);
    CHECK(out[0].key.clientPort == 51000u);
    n = netSnifferStoreQueryFiltered(&store, 0u, 0u, 0xC0A80121u, 2u, -1,
                                     0u, 4u, out, 4u, &total);
    CHECK(n == 1u);
    CHECK(total == 1u);
    CHECK(out[0].key.direction == 1u);
    n = netSnifferStoreQuery(&store, 0u, 0u, 4u, out, 4u, &total);
    CHECK(n == 2u);
    CHECK(total == 2u);
}


TEST_CASE("unknown protocol guess: magic wins over port, including encrypted S7") {
    const uint8_t tls[] = {0x16, 0x03, 0x01, 0x00, 0x20};
    const uint8_t ssh[] = {'S','S','H','-','2','.','0'};
    const uint8_t http[] = {'G','E','T',' ','/'};
    const uint8_t mbap[] = {0x00,0x01, 0x00,0x00, 0x00,0x06, 0x01, 0x03};
    const uint8_t s7[] = {0x03,0x00, 0x00,0x1f, 0x02,0xf0,0x80,0x32};
    const uint8_t fins[] = {'F','I','N','S'};
    const uint8_t dnp[] = {0x05, 0x64, 0x0c};
    const uint8_t iec[] = {0x68, 0x04, 0x00, 0x00};
    const uint8_t enip[] = {0x65, 0x00, 0x04, 0x00};
    const uint8_t opc[] = {'H','E','L','F'};
    const uint8_t smb[] = {0xff,'S','M','B'};
    // Content detection on attacker/custom ports.
    CHECK(netSnifferGuessProtocol(1502, mbap, sizeof(mbap), nullptr, 0) == NET_SNIFFER_GUESS_MODBUS_TCP);
    CHECK(netSnifferGuessProtocol(1102, s7, sizeof(s7), nullptr, 0) == NET_SNIFFER_GUESS_S7COMM);
    CHECK(netSnifferGuessProtocol(80, tls, sizeof(tls), nullptr, 0) == NET_SNIFFER_GUESS_TLS);
    CHECK(netSnifferGuessProtocol(22, ssh, sizeof(ssh), nullptr, 0) == NET_SNIFFER_GUESS_SSH);
    CHECK(netSnifferGuessProtocol(8080, http, sizeof(http), nullptr, 0) == NET_SNIFFER_GUESS_HTTP);
    CHECK(netSnifferGuessProtocol(1234, fins, sizeof(fins), nullptr, 0) == NET_SNIFFER_GUESS_FINS);
    CHECK(netSnifferGuessProtocol(1234, dnp, sizeof(dnp), nullptr, 0) == NET_SNIFFER_GUESS_DNP3);
    CHECK(netSnifferGuessProtocol(1234, iec, sizeof(iec), nullptr, 0) == NET_SNIFFER_GUESS_IEC104);
    CHECK(netSnifferGuessProtocol(1234, enip, sizeof(enip), nullptr, 0) == NET_SNIFFER_GUESS_ENIP);
    CHECK(netSnifferGuessProtocol(1234, opc, sizeof(opc), nullptr, 0) == NET_SNIFFER_GUESS_OPC_UA);
    CHECK(netSnifferGuessProtocol(1234, smb, sizeof(smb), nullptr, 0) == NET_SNIFFER_GUESS_SMB);
    // TLS on S7 port 102: magic overrides the port hint.
    CHECK(netSnifferGuessProtocol(102, tls, sizeof(tls), nullptr, 0) == NET_SNIFFER_GUESS_TLS);
    // Port fallback when no payload/magic.
    CHECK(netSnifferGuessProtocol(22, nullptr, 0, nullptr, 0) == NET_SNIFFER_GUESS_SSH);
    CHECK(netSnifferGuessProtocol(443, nullptr, 0, nullptr, 0) == NET_SNIFFER_GUESS_TLS);
    CHECK(netSnifferGuessProtocol(102, nullptr, 0, nullptr, 0) == NET_SNIFFER_GUESS_S7COMM);
    CHECK(netSnifferGuessProtocol(49876, nullptr, 0, nullptr, 0) == NET_SNIFFER_GUESS_UNKNOWN);
}

TEST_CASE("TCP protocol probe by content works on non-standard ports") {
    NetSnifferTuple t = {};
    t.srcIp = 0x0A000001u; t.dstIp = 0x0A000002u;
    t.srcPort = 51000u; t.dstPort = 1502u;
    const uint8_t mbap[] = {0x00,0x01, 0x00,0x00, 0x00,0x06, 0x01, 0x03};
    CHECK(netSnifferProtoProbePrefix(&t, mbap, sizeof(mbap)) == NET_SNIFFER_PROTO_MODBUS_TCP);
    t.dstPort = 1102u;
    const uint8_t s7[] = {0x03,0x00,0x00,0x1f,0x02,0xf0,0x80,0x32};
    CHECK(netSnifferProtoProbePrefix(&t, s7, sizeof(s7)) == NET_SNIFFER_PROTO_S7COMM);
    t.dstPort = 1502u;
    const uint8_t fins[] = {'F','I','N','S'};
    CHECK(netSnifferProtoProbePrefix(&t, fins, sizeof(fins)) == NET_SNIFFER_PROTO_FINS);
    const uint8_t tls[] = {0x16,0x03,0x01,0x00,0x20};
    CHECK(netSnifferProtoProbePrefix(&t, tls, sizeof(tls)) == NET_SNIFFER_PROTO_UNKNOWN);
}


TEST_CASE("CSV sampling intervals are independent for raw and daily") {
    // First observation is due for both, even with different intervals.
    CHECK(netSnifferSampleDue(false, 1000u, 0u, 60000u));
    CHECK(netSnifferSampleDue(false, 1000u, 0u, 5000u));
    // 10 s later: raw (60 s) throttled, daily (5 s) due.
    CHECK_FALSE(netSnifferSampleDue(true, 11000u, 1000u, 60000u));
    CHECK(netSnifferSampleDue(true, 11000u, 1000u, 5000u));
    // 65 s later both due; interval 0 always logs all lines.
    CHECK(netSnifferSampleDue(true, 66000u, 1000u, 60000u));
    CHECK(netSnifferSampleDue(true, 66000u, 1000u, 0u));
}

TEST_CASE("S7 reject diagnostics: reason counters and first rejected frame head") {
    NetSnifferS7Ctx ctx;
    netSnifferS7CtxInit(&ctx);
    NetSnifferTuple t = {};
    t.srcIp = 0x0A000001u; t.dstIp = 0x0A000002u;
    t.srcPort = 49174u; t.dstPort = 102u;
    const uint8_t badTpkt[] = {0x04,0x00,0x00,0x15,0x02,0xf0,0x80,0x32,0x01,0x00,0x00,
                               0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00};
    netSnifferS7HandleFrame(&ctx, &t, NET_SNIFFER_QUALITY_OK, 1000u, badTpkt,
                            sizeof(badTpkt), nullptr, nullptr);
    CHECK(ctx.reject[NET_SNIFFER_S7_REJ_TPKT] == 1u);
    CHECK(ctx.framesMalformed == 1u);
    CHECK(ctx.hasSample == 1u);
    CHECK(ctx.sampleLen == 21u);
    CHECK(memcmp(ctx.sample, badTpkt, 21u) == 0);

    // Second rejection counts its own reason but keeps the first sample.
    const uint8_t badPdu[] = {0x03,0x00,0x00,0x15,0x02,0xf0,0x80,0x99,0x01};
    netSnifferS7HandleFrame(&ctx, &t, NET_SNIFFER_QUALITY_OK, 1100u, badPdu,
                            sizeof(badPdu), nullptr, nullptr);
    CHECK(ctx.reject[NET_SNIFFER_S7_REJ_PDU] == 1u);
    CHECK(ctx.reject[NET_SNIFFER_S7_REJ_TPKT] == 1u);
    CHECK(ctx.framesMalformed == 2u);
    CHECK(ctx.hasSample == 1u);
    CHECK(ctx.sampleLen == 21u);

    // Valid Setup job through the feed: no rejects, no sample captured.
    NetSnifferS7Ctx ok;
    netSnifferS7CtxInit(&ok);
    std::vector<uint8_t> setup = makeS7Tpkt(makeS7Job(1u, makeS7SetupParam(480u),
                                                      std::vector<uint8_t>()));
    netSnifferS7Feed(&ok, &t, 0u, setup.data(), setup.size(), 1200u,
                     NET_SNIFFER_QUALITY_OK, 0u, nullptr, nullptr);
    for (uint32_t r = 0u; r < (uint32_t)NET_SNIFFER_S7_REJ_COUNT; ++r) {
        CHECK(ok.reject[r] == 0u);
    }
    CHECK(ok.framesMalformed == 0u);
    CHECK(ok.hasSample == 0u);
    CHECK(ok.framesOk >= 1u);

    // Same route, but the S7 header byte is wrong: PDU reject + 32-byte sample.
    NetSnifferS7Ctx viaFeed;
    netSnifferS7CtxInit(&viaFeed);
    std::vector<uint8_t> wrongS7;
    wrongS7.push_back(0x99u);
    for (int i = 0; i < 13; ++i) wrongS7.push_back(0x00u);
    std::vector<uint8_t> f3 = makeS7Tpkt(wrongS7);
    netSnifferS7Feed(&viaFeed, &t, 0u, f3.data(), f3.size(), 1300u,
                     NET_SNIFFER_QUALITY_OK, 0u, nullptr, nullptr);
    CHECK(viaFeed.reject[NET_SNIFFER_S7_REJ_PDU] == 1u);
    CHECK(viaFeed.hasSample == 1u);
    const uint8_t wantLen = (uint8_t)(f3.size() < 32u ? f3.size() : 32u);
    CHECK(viaFeed.sampleLen == wantLen);
    CHECK(memcmp(viaFeed.sample, f3.data(), wantLen) == 0);
}

TEST_CASE("S7CommPlus (0x72) header stats: V3 request, keep-alive, continuation, V2 response") {
    NetSnifferS7Ctx ctx;
    netSnifferS7CtxInit(&ctx);
    NetSnifferTuple t = {};
    t.srcIp = 0x0A000001u; t.dstIp = 0x0A000002u;
    t.srcPort = 49174u; t.dstPort = 102u;

    // V3 Request GetMultiVariables: 72 03 len(2) 20 <32-byte digest> 31 rsv func rsv seq ...
    std::vector<uint8_t> v3;
    v3.push_back(0x72u); v3.push_back(0x03u); pushBe16(v3, 0x0036u);
    v3.push_back(0x20u);
    for (int i = 0; i < 32; ++i) v3.push_back(0xA0u + (uint8_t)i);
    v3.push_back(0x31u);            // opcode Request
    pushBe16(v3, 0x0000u);
    pushBe16(v3, 0x054Cu);          // GetMultiVariables
    pushBe16(v3, 0x0000u);
    pushBe16(v3, 0x000Cu);          // seq
    v3.push_back(0x00u); v3.push_back(0x00u); v3.push_back(0x00u); // body filler
    v3.push_back(0x72u); v3.push_back(0x03u); v3.push_back(0x00u); v3.push_back(0x00u);
    std::vector<uint8_t> f3 = makeS7Tpkt(v3);
    netSnifferS7Feed(&ctx, &t, 0u, f3.data(), f3.size(), 1000u,
                     NET_SNIFFER_QUALITY_OK, 0u, nullptr, nullptr);
    CHECK(ctx.s7pTotal == 1u);
    CHECK(ctx.s7pV3 == 1u);
    CHECK(ctx.s7pRequests == 1u);
    CHECK(ctx.s7pFuncs[NET_SNIFFER_S7P_FN_GET_MULTI_VARIABLES] == 1u);
    CHECK(ctx.s7pMalformed == 0u);
    CHECK(ctx.s7pHasSample == 1u);
    CHECK(ctx.s7pSample[0] == 0x72u);
    CHECK(ctx.framesMalformed == 0u);            // no longer a classic-S7 reject

    // Keep-alive (version 0xFE)
    std::vector<uint8_t> ka;
    ka.push_back(0x72u); ka.push_back(0xFEu); ka.push_back(0x00u); ka.push_back(0x00u);
    for (int i = 0; i < 8; ++i) ka.push_back(0x00u);
    std::vector<uint8_t> fka = makeS7Tpkt(ka);
    netSnifferS7Feed(&ctx, &t, 0u, fka.data(), fka.size(), 1100u,
                     NET_SNIFFER_QUALITY_OK, 0u, nullptr, nullptr);
    CHECK(ctx.s7pKeepalive == 1u);

    // V3 continuation fragment (digest length byte != 0x20)
    std::vector<uint8_t> cont;
    cont.push_back(0x72u); cont.push_back(0x03u); cont.push_back(0x00u); cont.push_back(0x14u);
    cont.push_back(0x10u);
    for (int i = 0; i < 16; ++i) cont.push_back(0x55u);
    cont.push_back(0x72u); cont.push_back(0x03u); cont.push_back(0x00u); cont.push_back(0x00u);
    std::vector<uint8_t> fc = makeS7Tpkt(cont);
    netSnifferS7Feed(&ctx, &t, 0u, fc.data(), fc.size(), 1200u,
                     NET_SNIFFER_QUALITY_OK, 0u, nullptr, nullptr);
    CHECK(ctx.s7pContinuation == 1u);
    CHECK(ctx.s7pMalformed == 0u);

    // V2 Response SetVariable (opcode 0x32, function 0x04F2)
    std::vector<uint8_t> v2;
    v2.push_back(0x72u); v2.push_back(0x02u); v2.push_back(0x00u); v2.push_back(0x18u);
    v2.push_back(0x32u);            // opcode Response
    pushBe16(v2, 0x0000u);
    pushBe16(v2, 0x04F2u);          // SetVariable
    pushBe16(v2, 0x0000u);
    pushBe16(v2, 0x0007u);          // seq
    v2.push_back(0x00u); v2.push_back(0x00u);
    v2.push_back(0x72u); v2.push_back(0x02u); v2.push_back(0x00u); v2.push_back(0x00u);
    std::vector<uint8_t> fv2 = makeS7Tpkt(v2);
    netSnifferS7Feed(&ctx, &t, 0u, fv2.data(), fv2.size(), 1300u,
                     NET_SNIFFER_QUALITY_OK, 0u, nullptr, nullptr);
    CHECK(ctx.s7pResponses == 1u);
    CHECK(ctx.s7pFuncs[NET_SNIFFER_S7P_FN_SET_VARIABLE] == 1u);
    CHECK(ctx.s7pTotal == 4u);
    CHECK(ctx.s7pMalformed == 0u);
}

struct TestS7pObsSink { std::vector<NetSnifferObservation> items; };
static void testS7pObsCb(void* user, const NetSnifferObservation* o) {
    if (user && o) static_cast<TestS7pObsSink*>(user)->items.push_back(*o);
}

TEST_CASE("S7CommPlus notification value list emits observations") {
    NetSnifferS7Ctx ctx;
    netSnifferS7CtxInit(&ctx);
    NetSnifferTuple t = {};
    t.srcIp = 0x0A000001u; t.dstIp = 0x0A000002u;
    t.srcPort = 102u; t.dstPort = 49174u;

    std::vector<uint8_t> n;
    n.push_back(0x72u); n.push_back(0x03u); pushBe16(n, 0x0040u);
    n.push_back(0x20u);
    for (int i = 0; i < 32; ++i) n.push_back(0x30u);
    n.push_back(0x33u);                                   // opcode Notification
    n.push_back(0x70u); n.push_back(0x00u); n.push_back(0x00u); n.push_back(0x01u); // subscr id
    pushBe16(n, 0x0400u);                                  // unknown2
    pushBe16(n, 0x0000u);                                  // unknown3
    pushBe16(n, 0x0000u);                                  // unknown4
    n.push_back(0x05u);                                    // credit tick
    n.push_back(0x01u);                                    // seq (varuint)
    n.push_back(0x01u);                                    // change counter
    n.push_back(0x9Bu); n.push_back(0x01u);                // rc 0x9b, item 1
    n.push_back(0x00u); n.push_back(0x02u); n.push_back(0x2Au);   // USINT 42
    n.push_back(0x9Bu); n.push_back(0x05u);                // item 5
    n.push_back(0x00u); n.push_back(0x04u); n.push_back(0x81u); n.push_back(0x48u); // UDINT 200
    n.push_back(0x00u);                                    // list terminator
    n.push_back(0x72u); n.push_back(0x03u); n.push_back(0x00u); n.push_back(0x00u);
    std::vector<uint8_t> frame = makeS7Tpkt(n);

    TestS7pObsSink sink;
    netSnifferS7Feed(&ctx, &t, 1u, frame.data(), frame.size(), 1000u,
                     NET_SNIFFER_QUALITY_OK, 0u, testS7pObsCb, &sink);
    CHECK(ctx.s7pNotifications == 1u);
    CHECK(sink.items.size() == 2u);
    if (sink.items.size() == 2u) {
        CHECK(sink.items[0].offset == 1u);
        CHECK(sink.items[0].value32 == 42u);
        CHECK(sink.items[0].dataLength == 1u);
        CHECK(sink.items[1].offset == 5u);
        CHECK(sink.items[1].value32 == 200u);
        CHECK(sink.items[1].dataLength == 2u);
        CHECK(sink.items[0].protocol == NET_SNIFFER_PROTO_S7COMM);
    }
    CHECK(ctx.s7pValues == 2u);

    // Second variation: subscr id < 0x70000000 with unknown2=0x0400 → 2-byte seq/ccnt, no credit tick.
    NetSnifferS7Ctx ctx2;
    netSnifferS7CtxInit(&ctx2);
    std::vector<uint8_t> n2;
    n2.push_back(0x72u); n2.push_back(0x03u); pushBe16(n2, 0x0040u);
    n2.push_back(0x20u);
    for (int i = 0; i < 32; ++i) n2.push_back(0x30u);
    n2.push_back(0x33u);
    n2.push_back(0x10u); n2.push_back(0x00u); n2.push_back(0x00u); n2.push_back(0x02u); // subscr < 0x70..
    pushBe16(n2, 0x0400u); pushBe16(n2, 0x0000u); pushBe16(n2, 0x0000u);
    n2.push_back(0x07u); n2.push_back(0x01u);              // seq u8 + change counter u8
    n2.push_back(0x92u);                                    // rc 0x92: item as ntohl
    n2.push_back(0x00u); n2.push_back(0x00u); n2.push_back(0x00u); n2.push_back(0x22u); // item 0x22
    n2.push_back(0x00u); n2.push_back(0x0Eu);               // REAL
    n2.push_back(0x43u); n2.push_back(0x7Au); n2.push_back(0x00u); n2.push_back(0x00u); // 250.0f
    n2.push_back(0x00u);
    n2.push_back(0x72u); n2.push_back(0x03u); n2.push_back(0x00u); n2.push_back(0x00u);
    std::vector<uint8_t> frame2 = makeS7Tpkt(n2);
    TestS7pObsSink sink2;
    netSnifferS7Feed(&ctx2, &t, 1u, frame2.data(), frame2.size(), 1100u,
                     NET_SNIFFER_QUALITY_OK, 0u, testS7pObsCb, &sink2);
    CHECK(sink2.items.size() == 1u);
    if (sink2.items.size() == 1u) {
        CHECK(sink2.items[0].offset == 0x22u);
        CHECK(sink2.items[0].value32 == 0x437A0000u);
        CHECK(sink2.items[0].dataLength == 4u);
    }
    CHECK(ctx2.s7pValues == 1u);
}

TEST_CASE("S7CommPlus SetVariable request and GetMultiVariables response emit values") {
    NetSnifferTuple t = {};
    t.srcIp = 0x0A000001u; t.dstIp = 0x0A000002u;
    t.srcPort = 49174u; t.dstPort = 102u;

    // A) SetVariable request (0x31 / 0x04F2)
    NetSnifferS7Ctx ctxA;
    netSnifferS7CtxInit(&ctxA);
    std::vector<uint8_t> a;
    a.push_back(0x72u); a.push_back(0x03u); pushBe16(a, 0x0040u);
    a.push_back(0x20u);
    for (int i = 0; i < 32; ++i) a.push_back(0x30u);
    a.push_back(0x31u);                                   // Request
    pushBe16(a, 0x0000u);
    pushBe16(a, 0x04F2u);                                 // SetVariable
    pushBe16(a, 0x0000u);
    pushBe16(a, 0x0007u);                                 // seq
    a.push_back(0x11u); a.push_back(0x22u); a.push_back(0x33u); a.push_back(0x44u); // session
    a.push_back(0x00u);                                   // transport flags
    a.push_back(0x00u); a.push_back(0x00u); a.push_back(0x00u); a.push_back(0x10u); // obj id
    a.push_back(0x01u);                                   // item count 1
    a.push_back(0x0Au);                                   // item id 10
    a.push_back(0x00u); a.push_back(0x04u); a.push_back(0x7Bu);  // UDINT 123
    a.push_back(0x72u); a.push_back(0x03u); a.push_back(0x00u); a.push_back(0x00u);
    std::vector<uint8_t> fa = makeS7Tpkt(a);
    TestS7pObsSink sinkA;
    netSnifferS7Feed(&ctxA, &t, 0u, fa.data(), fa.size(), 2000u,
                     NET_SNIFFER_QUALITY_OK, 0u, testS7pObsCb, &sinkA);
    CHECK(sinkA.items.size() == 1u);
    if (sinkA.items.size() == 1u) {
        CHECK(sinkA.items[0].kind == NET_SNIFFER_OBS_S7_WRITE_VAR);
        CHECK(sinkA.items[0].offset == 10u);
        CHECK(sinkA.items[0].value32 == 123u);
    }
    CHECK(ctxA.s7pValues == 1u);

    // B) GetMultiVariables response (0x32 / 0x054C)
    NetSnifferS7Ctx ctxB;
    netSnifferS7CtxInit(&ctxB);
    std::vector<uint8_t> b;
    b.push_back(0x72u); b.push_back(0x03u); pushBe16(b, 0x0040u);
    b.push_back(0x20u);
    for (int i = 0; i < 32; ++i) b.push_back(0x30u);
    b.push_back(0x32u);                                   // Response
    pushBe16(b, 0x0000u);
    pushBe16(b, 0x054Cu);                                 // GetMultiVariables
    pushBe16(b, 0x0000u);
    pushBe16(b, 0x0008u);                                 // seq
    b.push_back(0x00u);                                   // transport flags
    b.push_back(0x00u);                                   // return value 0
    b.push_back(0x07u);                                   // item 7
    b.push_back(0x00u); b.push_back(0x03u); b.push_back(0x12u); b.push_back(0x34u); // UINT 0x1234
    b.push_back(0x08u);                                   // item 8
    b.push_back(0x00u); b.push_back(0x02u); b.push_back(0x2Au); // USINT 42
    b.push_back(0x00u);                                   // terminator
    b.push_back(0x72u); b.push_back(0x03u); b.push_back(0x00u); b.push_back(0x00u);
    std::vector<uint8_t> fb = makeS7Tpkt(b);
    TestS7pObsSink sinkB;
    netSnifferS7Feed(&ctxB, &t, 1u, fb.data(), fb.size(), 2100u,
                     NET_SNIFFER_QUALITY_OK, 0u, testS7pObsCb, &sinkB);
    CHECK(sinkB.items.size() == 2u);
    if (sinkB.items.size() == 2u) {
        CHECK(sinkB.items[0].kind == NET_SNIFFER_OBS_S7_READ_VAR);
        CHECK(sinkB.items[0].offset == 7u);
        CHECK(sinkB.items[0].value32 == 0x1234u);
        CHECK(sinkB.items[1].offset == 8u);
        CHECK(sinkB.items[1].value32 == 42u);
    }
    CHECK(ctxB.s7pValues == 2u);
}

TEST_CASE("S7CommPlus Explore body strings are captured (names)") {
    NetSnifferS7Ctx ctx;
    netSnifferS7CtxInit(&ctx);
    NetSnifferTuple t = {};
    t.srcIp = 0x0A000001u; t.dstIp = 0x0A000002u;
    t.srcPort = 49175u; t.dstPort = 102u;

    std::vector<uint8_t> n;
    n.push_back(0x72u); n.push_back(0x03u); pushBe16(n, 0x0040u);
    n.push_back(0x20u);
    for (int i = 0; i < 32; ++i) n.push_back(0x30u);
    n.push_back(0x32u);                       // Response
    pushBe16(n, 0x0000u);
    pushBe16(n, 0x04BBu);                     // Explore
    pushBe16(n, 0x0000u);
    pushBe16(n, 0x0002u);                     // seq
    n.push_back(0x00u);                       // transport flags
    const char* txt = "MotorSpeed";
    for (const char* p = txt; *p; ++p) n.push_back((uint8_t)*p);
    n.push_back(0x00u); n.push_back(0x00u);
    n.push_back(0x72u); n.push_back(0x03u); n.push_back(0x00u); n.push_back(0x00u);
    std::vector<uint8_t> fr = makeS7Tpkt(n);
    netSnifferS7Feed(&ctx, &t, 0u, fr.data(), fr.size(), 3000u,
                     NET_SNIFFER_QUALITY_OK, 0u, nullptr, nullptr);
    CHECK(ctx.s7pNameCount == 1u);
    if (ctx.s7pNameCount == 1u) CHECK(strcmp(ctx.s7pNames[0], "MotorSpeed") == 0);

    // second frame: another name (short strings <4 ignored)
    std::vector<uint8_t> m = n;
    // rebuild with "ab" then "MotorSpeed" + "Valve_Open"
    std::vector<uint8_t> n2;
    n2.push_back(0x72u); n2.push_back(0x03u); pushBe16(n2, 0x0040u);
    n2.push_back(0x20u);
    for (int i = 0; i < 32; ++i) n2.push_back(0x30u);
    n2.push_back(0x32u); pushBe16(n2, 0x0000u); pushBe16(n2, 0x0586u);
    pushBe16(n2, 0x0000u); pushBe16(n2, 0x0003u); n2.push_back(0x00u);
    n2.push_back('a'); n2.push_back('b'); n2.push_back(0x00u);   // too short
    const char* txt2 = "Valve_Open";
    for (const char* p = txt2; *p; ++p) n2.push_back((uint8_t)*p);
    n2.push_back(0x00u);
    n2.push_back(0x72u); n2.push_back(0x03u); n2.push_back(0x00u); n2.push_back(0x00u);
    std::vector<uint8_t> fr2 = makeS7Tpkt(n2);
    netSnifferS7Feed(&ctx, &t, 0u, fr2.data(), fr2.size(), 3100u,
                     NET_SNIFFER_QUALITY_OK, 0u, nullptr, nullptr);
    CHECK(ctx.s7pNameCount == 2u);
    if (ctx.s7pNameCount == 2u) CHECK(strcmp(ctx.s7pNames[1], "Valve_Open") == 0);
}

TEST_CASE("S7CommPlus SetMultiVariables request emits values") {
    NetSnifferS7Ctx ctx;
    netSnifferS7CtxInit(&ctx);
    NetSnifferTuple t = {};
    t.srcIp = 0x0A000001u; t.dstIp = 0x0A000002u;
    t.srcPort = 49176u; t.dstPort = 102u;

    std::vector<uint8_t> n;
    n.push_back(0x72u); n.push_back(0x03u); pushBe16(n, 0x0040u);
    n.push_back(0x20u);
    for (int i = 0; i < 32; ++i) n.push_back(0x30u);
    n.push_back(0x31u);                       // Request
    pushBe16(n, 0x0000u);
    pushBe16(n, 0x0542u);                     // SetMultiVariables
    pushBe16(n, 0x0000u);
    pushBe16(n, 0x0004u);                     // seq
    n.push_back(0x11u); n.push_back(0x22u); n.push_back(0x33u); n.push_back(0x44u); // session
    n.push_back(0x00u);                       // flags
    n.push_back(0x00u); n.push_back(0x00u); n.push_back(0x00u); n.push_back(0x00u); // link id 0
    n.push_back(0x01u);                       // item count 1
    n.push_back(0x02u);                       // n fields
    // item address: crc 0, id DB1 (0x8a0e0001 as VLQ varuint), depth 1, sub 2550
    n.push_back(0x00u);                       // crc 0
    pushVarUint(n, 0x8A0E0001ull);            // DB1
    n.push_back(0x01u);                       // depth 1
    pushVarUint(n, 2550u);                    // area sub (value actual)
    // value: itemnumber 5 + UDINT 42
    n.push_back(0x05u);
    n.push_back(0x00u); n.push_back(0x04u); n.push_back(0x2Au);
    n.push_back(0x00u);                       // fill byte
    n.push_back(0x72u); n.push_back(0x03u); n.push_back(0x00u); n.push_back(0x00u);
    std::vector<uint8_t> f = makeS7Tpkt(n);
    TestS7pObsSink sink;
    netSnifferS7Feed(&ctx, &t, 0u, f.data(), f.size(), 4000u, NET_SNIFFER_QUALITY_OK, 0u,
                     testS7pObsCb, &sink);
    CHECK(ctx.s7pValues == 1u);
    CHECK(sink.items.size() == 1u);
    if (sink.items.size() == 1u) {
        CHECK(sink.items[0].kind == NET_SNIFFER_OBS_S7_WRITE_VAR);
        CHECK(sink.items[0].offset == 5u);
        CHECK(sink.items[0].value32 == 42u);
    }
}

TEST_CASE("S7CommPlus GetMultiVariables request body sample captured") {
    NetSnifferS7Ctx ctx;
    netSnifferS7CtxInit(&ctx);
    NetSnifferTuple t = {};
    t.srcIp = 0x0A000001u; t.dstIp = 0x0A000002u;
    t.srcPort = 49177u; t.dstPort = 102u;
    std::vector<uint8_t> n;
    n.push_back(0x72u); n.push_back(0x03u); pushBe16(n, 0x0040u);
    n.push_back(0x20u);
    for (int i = 0; i < 32; ++i) n.push_back(0x30u);
    n.push_back(0x31u);
    pushBe16(n, 0x0000u);
    pushBe16(n, 0x054Cu);   // GetMultiVariables
    pushBe16(n, 0x0000u);
    pushBe16(n, 0x0009u);
    n.push_back(0x11u); n.push_back(0x22u); n.push_back(0x33u); n.push_back(0x44u);
    n.push_back(0x00u);
    n.push_back(0x00u); n.push_back(0x00u); n.push_back(0x00u); n.push_back(0x00u); // link id 0
    n.push_back(0x01u);        // item count 1
    n.push_back(0x04u);        // n fields
    n.push_back(0xABu); n.push_back(0xCDu);   // fake address bytes (skip fails ok)
    n.push_back(0x72u); n.push_back(0x03u); n.push_back(0x00u); n.push_back(0x00u);
    std::vector<uint8_t> f = makeS7Tpkt(n);
    netSnifferS7Feed(&ctx, &t, 0u, f.data(), f.size(), 5000u, NET_SNIFFER_QUALITY_OK, 0u,
                     nullptr, nullptr);
    CHECK(ctx.s7pReqSampleLen > 0u);
    CHECK(ctx.s7pReqSample[0] == 0x00u);   // body starts at link id 0
}
