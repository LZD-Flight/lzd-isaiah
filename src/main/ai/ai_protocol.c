#include "platform.h"

#include <string.h>

#include "ai/ai_protocol.h"

// Machine-readable firmware identity.  The codec reads protocolVersion from
// this object, so the production artifact and its build manifest cannot drift
// from the version used on the wire.
#if defined(__APPLE__)
#define AI_PROTOCOL_IDENTITY_ATTRIBUTES __attribute__((used))
#else
#define AI_PROTOCOL_IDENTITY_ATTRIBUTES __attribute__((used, section(".ai_protocol_identity")))
#endif
const aiProtocolIdentity_t aiProtocolIdentity
    AI_PROTOCOL_IDENTITY_ATTRIBUTES = {
    .manifestVersion = AI_PROTOCOL_IDENTITY_MANIFEST_VERSION,
    .protocolVersion = AI_PROTOCOL_VERSION,
    .protocolRevision = AI_PROTOCOL_REVISION,
};
#undef AI_PROTOCOL_IDENTITY_ATTRIBUTES

const aiProtocolIdentity_t *aiProtocolGetIdentity(void)
{
    __asm__ volatile ("" : : "r" (&aiProtocolIdentity) : "memory");
    return &aiProtocolIdentity;
}

static uint16_t readU16(const uint8_t *p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }
static uint32_t readU32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint64_t readU64(const uint8_t *p) { return (uint64_t)readU32(p) | ((uint64_t)readU32(p + 4) << 32); }
static void writeU16(uint8_t *p, uint16_t v) { p[0] = v; p[1] = v >> 8; }
static void writeU32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static void writeU64(uint8_t *p, uint64_t v) { writeU32(p, v); writeU32(p + 4, v >> 32); }

uint32_t aiCrc32c(const uint8_t *data, size_t length)
{
    uint32_t crc = 0xFFFFFFFFU;
    while (length--) {
        crc ^= *data++;
        for (unsigned bit = 0; bit < 8; bit++) {
            crc = (crc >> 1) ^ (0x82F63B78U & (uint32_t)-(int32_t)(crc & 1U));
        }
    }
    return crc ^ 0xFFFFFFFFU;
}

bool aiSequenceIsNewer(uint32_t candidate, uint32_t previous)
{
    return candidate != previous && (int32_t)(candidate - previous) > 0;
}

uint16_t aiProtocolSampleDeltaUs(uint32_t sampleTimeUs, uint32_t previousSampleTimeUs, bool previousSampleValid)
{
    if (!previousSampleValid) return AI_IMU_SAMPLE_DT_UNAVAILABLE;
    const uint32_t deltaUs = sampleTimeUs - previousSampleTimeUs;
    return deltaUs > 0U && deltaUs <= UINT16_MAX ? (uint16_t)deltaUs : AI_IMU_SAMPLE_DT_UNAVAILABLE;
}

void aiProtocolAccelFromBetaflight(const float betaflightAccel[3], float accelOneG, float accelFrd[3])
{
    const float scale = accelOneG > 0.0f ? 9.80665f / accelOneG : 0.0f;
    // Betaflight accADC is the gravity-direction vector. COMPANION_V1
    // carries specific force in the same body FRD axes, hence the negation.
    for (unsigned axis = 0; axis < 3; axis++) {
        accelFrd[axis] = -betaflightAccel[axis] * scale;
    }
}

uint32_t aiProtocolMakeBootId(uint32_t uid0, uint32_t uid1, uint32_t uid2, uint32_t bootEntropy)
{
    uint32_t value = 2166136261U;
    const uint32_t words[] = { uid0, uid1, uid2, bootEntropy };
    for (unsigned word = 0; word < 4; word++) {
        for (unsigned byte = 0; byte < 4; byte++) {
            value ^= (words[word] >> (byte * 8U)) & 0xffU;
            value *= 16777619U;
        }
    }
    return value ? value : 1U;
}

static size_t cobsDecode(const uint8_t *input, size_t length, uint8_t *output)
{
    size_t read = 0, written = 0;
    while (read < length) {
        const uint8_t code = input[read++];
        if (!code || read + code - 1U > length) return 0;
        for (uint8_t i = 1; i < code; i++) output[written++] = input[read++];
        if (code != 0xFF && read < length) output[written++] = 0;
        if (written > AI_MAX_DECODED_SIZE) return 0;
    }
    return written;
}

static size_t cobsEncode(const uint8_t *input, size_t length, uint8_t *output)
{
    size_t read = 0, written = 1, codeIndex = 0;
    uint8_t code = 1;
    while (read < length) {
        if (input[read] == 0) {
            output[codeIndex] = code; code = 1; codeIndex = written++; read++;
        } else {
            output[written++] = input[read++];
            if (++code == 0xFF) { output[codeIndex] = code; code = 1; codeIndex = written++; }
        }
    }
    output[codeIndex] = code;
    return written;
}

aiProtocolResult_e aiProtocolDecode(const uint8_t *encoded, size_t encodedLength, aiPacket_t *packet)
{
    uint8_t decoded[AI_MAX_DECODED_SIZE];
    const size_t length = cobsDecode(encoded, encodedLength, decoded);
    if (!length) return AI_PROTOCOL_ERR_COBS;
    if (length < AI_HEADER_SIZE + AI_CRC_SIZE) return AI_PROTOCOL_ERR_LENGTH;
    if (readU16(decoded) != AI_PROTOCOL_MAGIC) return AI_PROTOCOL_ERR_MAGIC;
    if (decoded[2] != aiProtocolGetIdentity()->protocolVersion) return AI_PROTOCOL_ERR_VERSION;
    if (readU16(decoded + 6) != 0) return AI_PROTOCOL_ERR_FLAGS;
    const uint16_t payloadLength = readU16(decoded + 4);
    if (payloadLength > AI_MAX_PAYLOAD_SIZE || length != AI_HEADER_SIZE + payloadLength + AI_CRC_SIZE) return AI_PROTOCOL_ERR_LENGTH;
    if (readU32(decoded + AI_HEADER_SIZE + payloadLength) != aiCrc32c(decoded, AI_HEADER_SIZE + payloadLength)) return AI_PROTOCOL_ERR_CRC;
    packet->msgId = decoded[3];
    packet->payloadLen = payloadLength;
    packet->sequence = readU32(decoded + 8);
    packet->timestampUs = readU64(decoded + 12);
    memcpy(packet->payload, decoded + AI_HEADER_SIZE, payloadLength);
    return AI_PROTOCOL_OK;
}

size_t aiProtocolEncode(uint8_t msgId, uint32_t sequence, uint64_t timestampUs,
    const uint8_t *payload, uint16_t payloadLength, uint8_t *output, size_t outputCapacity)
{
    if (payloadLength > AI_MAX_PAYLOAD_SIZE || outputCapacity < AI_MAX_ENCODED_SIZE) return 0;
    uint8_t decoded[AI_MAX_DECODED_SIZE] = {0};
    writeU16(decoded, AI_PROTOCOL_MAGIC); decoded[2] = aiProtocolGetIdentity()->protocolVersion; decoded[3] = msgId;
    writeU16(decoded + 4, payloadLength); writeU32(decoded + 8, sequence); writeU64(decoded + 12, timestampUs);
    if (payloadLength) memcpy(decoded + AI_HEADER_SIZE, payload, payloadLength);
    writeU32(decoded + AI_HEADER_SIZE + payloadLength, aiCrc32c(decoded, AI_HEADER_SIZE + payloadLength));
    const size_t encodedLength = cobsEncode(decoded, AI_HEADER_SIZE + payloadLength + AI_CRC_SIZE, output);
    output[encodedLength] = 0;
    return encodedLength + 1U;
}

void aiStreamDecoderInit(aiStreamDecoder_t *decoder) { memset(decoder, 0, sizeof(*decoder)); }

aiProtocolResult_e aiStreamDecoderPush(aiStreamDecoder_t *decoder, uint8_t byte, aiPacket_t *packet)
{
    if (byte) {
        if (decoder->length < sizeof(decoder->encoded)) decoder->encoded[decoder->length++] = byte;
        else decoder->overflow = true;
        return AI_PROTOCOL_INCOMPLETE;
    }
    if (!decoder->length && !decoder->overflow) return AI_PROTOCOL_INCOMPLETE;
    const aiProtocolResult_e result = decoder->overflow ? AI_PROTOCOL_ERR_OVERFLOW : aiProtocolDecode(decoder->encoded, decoder->length, packet);
    decoder->length = 0; decoder->overflow = false;
    return result;
}
