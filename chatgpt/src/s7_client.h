// s7_client.h — minimal S7comm client (ISO-on-TCP, port 102) for Siemens PLCs.
//
// Used as the fallback protocol for the Modbus-TCP pack: some S7-1200/1500 CPUs
// cannot run MB_SERVER, but every one of them answers S7comm when "permit access
// with PUT/GET" is enabled and the data block is not optimised.
//
// Transport is TPKT (RFC1006) + COTP (connection request/confirm) + S7 PDU
// (Setup Communication 0xF0, Read Var 0x04). Plain BSD sockets, so the same
// code runs on lwIP (ESP32-P4) and on a host for the native tests.
//
// Addressing follows the PLC: byte offset in the block is `byteOffset`; the wire
// address is in bits. Only 16-bit words are read (int/word); a Real/DInt spans
// two consecutive words and the caller joins them (AB = big-endian, as Siemens
// stores them).

#pragma once

#include <stddef.h>
#include <stdint.h>

// S7 areas (parameter "area" of a var spec).
enum : uint8_t {
    S7_AREA_DB = 0x84,
    S7_AREA_M  = 0x81,
    S7_AREA_I  = 0x82,
    S7_AREA_Q  = 0x83,
};

// One request can carry this many items; 24 separate values (temperature, part
// count, …) still fit, and a contiguous block needs only one item.
#define S7_MAX_ITEMS 32

struct S7Client {
    int      fd;            // -1 when closed
    uint16_t pduLength;     // negotiated (payload bytes)
    uint16_t pduRef;        // rolling reference
    uint8_t  rack;
    uint8_t  slot;
    uint32_t timeoutMs;
};

struct S7ReadItem {
    uint8_t  area;          // S7_AREA_*
    uint16_t db;            // block number (DB) or 0 for M/I/Q
    uint32_t byteOffset;    // start byte inside the block
    uint16_t words;         // number of 16-bit words
    uint8_t  error;         // preenchido em falha: código S7 do item (0x0A = DB optimizado)
};

// Frame builders (exposed for the native codec test). Each returns the number of
// bytes written into `out`, or 0 when the buffer is too small.
size_t s7BuildConnectionRequest(uint8_t* out, size_t cap, uint8_t rack, uint8_t slot);
size_t s7BuildSetupCommunication(uint8_t* out, size_t cap, uint16_t pduLength, uint16_t pduRef);
size_t s7BuildReadRequest(uint8_t* out, size_t cap, const S7ReadItem* items, uint8_t count, uint16_t pduRef);

// Parse a Read Var response: fills `outWords` (count*words values) and returns
// true on success. `len` is the TPKT frame length received.
bool s7ParseReadResponse(const uint8_t* frame, size_t len, const S7ReadItem* items,
                         uint8_t count, uint16_t* outWords);

// Connection lifecycle (blocking, timeout in milliseconds).
bool s7Connect(S7Client& c, const char* host, uint16_t port, uint8_t rack, uint8_t slot, uint32_t timeoutMs);
void s7Close(S7Client& c);

// Read up to 8 items in one request. `outWords` holds count*words values, item
// by item. Returns false on any transport/protocol error (connection is closed).
bool s7Read(S7Client& c, S7ReadItem* items, uint8_t count, uint16_t* outWords);

// Frame de escrita (exposto para o teste nativo do codec).
size_t s7BuildWriteRequest(uint8_t* out, size_t cap, uint8_t area, uint16_t db,
                           uint32_t byteOffset, const uint16_t* words, uint16_t count,
                           uint16_t pduRef);

// Write Var (função 0x05) de `count` palavras para uma área. Devolve false em
// falha de transporte/protocolo; `itemError` recebe o código S7 do item (0xFF ok).
bool s7Write(S7Client& c, uint8_t area, uint16_t db, uint32_t byteOffset,
             const uint16_t* words, uint16_t count, uint8_t* itemError = nullptr);
