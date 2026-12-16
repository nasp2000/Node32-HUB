#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "../../chatgpt/src/net_sniffer_capture.h"
#include "../../chatgpt/src/net_sniffer_proto.h"
#include "../../chatgpt/src/net_sniffer_tcp.h"
#include "../../chatgpt/src/net_sniffer_modbus_tcp.h"
#include "../../chatgpt/src/net_sniffer_store.h"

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
