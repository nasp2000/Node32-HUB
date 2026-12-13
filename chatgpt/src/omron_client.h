// omron_client.h — minimal Omron FINS/TCP client (port 9600) for Omron PLCs.
//
// Scope (phase 1): read words from DM. FINS/TCP = a 16-byte node handshake
// ("FINS" + length + command + error + client node) followed by FINS commands
// inside the same connection. Plain BSD sockets, so the same code runs on the
// P4 (lwIP) and on the host for the native tests — same shape as s7_client.
//
// The area codes come from the W342 FINS manual; only DM is enabled until a
// bench PLC confirms the others. Do not guess the table into the client.
#pragma once

#include <stddef.h>
#include <stdint.h>

// Memory areas (FINS "memory area code", 2 bytes).
enum : uint16_t {
    OMRON_AREA_DM   = 0x82,   // D (data memory), word access
    OMRON_AREA_CIO  = 0xB0,   // CIO, word access (confirm on bench)
    OMRON_AREA_WR   = 0xB1,   // W (work), word access (confirm on bench)
    OMRON_AREA_HR   = 0xB2,   // H (holding), word access (confirm on bench)
};

#define OMRON_MAX_WORDS 32    // one read per frame, like the S7 client

struct OmronClient {
    int      fd;              // -1 when closed
    uint8_t  plcNode;         // destination FINS node (usually last IP octet)
    uint8_t  ourNode;         // node assigned by the PLC in the handshake
    uint8_t  sid;             // rolling service id
    uint32_t timeoutMs;
    bool     udp;             // true = FINS/UDP (sem handshake); false = FINS/TCP
};

// Connect + FINS/TCP node handshake. `node` = the PLC's FINS node (0 = let the
// PLC answer with its own; send 0 and the client adopts the reply).
// `node` = 0 usa o último octeto do IP (convenção Omron).
bool omronConnect(OmronClient& c, const char* host, uint16_t port, uint8_t node, uint32_t timeoutMs,
                  bool udp = false);
void omronClose(OmronClient& c);

// Frames exposed for the native codec test. Return bytes written, 0 on error.
size_t omronBuildNodeRequest(uint8_t* out, size_t cap, uint8_t clientNode);
size_t omronBuildReadFrame(uint8_t* out, size_t cap, uint16_t area, uint16_t word,
                           uint16_t count, uint8_t plcNode, uint8_t ourNode, uint8_t sid);

// Frame de escrita (MRC 01 / SRC 02), exposto para o teste nativo.
size_t omronBuildWriteFrame(uint8_t* out, size_t cap, uint16_t area, uint16_t word,
                            uint16_t count, const uint16_t* words,
                            uint8_t plcNode, uint8_t ourNode, uint8_t sid);

// Escreve `count` palavras (Write Var na mesma área). `endCode` recebe o MRES.
bool omronWriteWords(OmronClient& c, uint16_t area, uint16_t word, uint16_t count,
                     const uint16_t* words, uint16_t* endCode = nullptr);

// Parse a Memory Area Read response. `endCode` receives the FINS end code
// (0x0000 = normal); returns false on a short/invalid frame or an error code.
bool omronParseReadResponse(const uint8_t* frame, size_t len, uint16_t* outWords,
                            uint16_t count, uint16_t* endCode);

// Read `count` words (<= OMRON_MAX_WORDS) starting at `word` in `area`.
bool omronReadWords(OmronClient& c, uint16_t area, uint16_t word, uint16_t count,
                    uint16_t* outWords, uint16_t* endCode = nullptr);
