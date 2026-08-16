#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define AI_PROTOCOL_MAGIC 0x5A4CU
#define AI_PROTOCOL_VERSION 1U
#define AI_PROTOCOL_REVISION "PHASE1A_FINAL"
#define AI_PROTOCOL_IDENTITY_MANIFEST_VERSION 1U
#define AI_PROTOCOL_REVISION_CAPACITY 16U
#define AI_HEADER_SIZE 20U
#define AI_CRC_SIZE 4U
#define AI_MAX_DECODED_SIZE 256U
#define AI_MAX_PAYLOAD_SIZE (AI_MAX_DECODED_SIZE - AI_HEADER_SIZE - AI_CRC_SIZE)
#define AI_MAX_ENCODED_SIZE (AI_MAX_DECODED_SIZE + 2U)
#define AI_PHASE1_IMU_NOMINAL_RATE_HZ 250U
#define AI_PHASE1_IMU_NOMINAL_PERIOD_US (1000000U / AI_PHASE1_IMU_NOMINAL_RATE_HZ)
#define AI_IMU_SAMPLE_DT_UNAVAILABLE 0U

typedef enum {
    AI_MSG_ORIN_HEARTBEAT = 0x01,
    AI_MSG_CTBR_COMMAND = 0x02,
    AI_MSG_H7_STATUS = 0x81,
    AI_MSG_IMU_SAMPLE = 0x82,
} aiMessageId_e;

typedef enum {
    AI_PROTOCOL_OK = 0,
    AI_PROTOCOL_INCOMPLETE,
    AI_PROTOCOL_ERR_OVERFLOW,
    AI_PROTOCOL_ERR_COBS,
    AI_PROTOCOL_ERR_LENGTH,
    AI_PROTOCOL_ERR_MAGIC,
    AI_PROTOCOL_ERR_VERSION,
    AI_PROTOCOL_ERR_FLAGS,
    AI_PROTOCOL_ERR_CRC,
} aiProtocolResult_e;

typedef struct {
    uint32_t manifestVersion;
    uint32_t protocolVersion;
    char protocolRevision[AI_PROTOCOL_REVISION_CAPACITY];
} aiProtocolIdentity_t;

extern const aiProtocolIdentity_t aiProtocolIdentity;
const aiProtocolIdentity_t *aiProtocolGetIdentity(void);

typedef struct {
    uint8_t msgId;
    uint16_t payloadLen;
    uint32_t sequence;
    // For AI_MSG_IMU_SAMPLE this is sample_time_us: the H7 monotonic
    // sampling time of the current published IMU sample.
    uint64_t timestampUs;
    uint8_t payload[AI_MAX_PAYLOAD_SIZE];
} aiPacket_t;

typedef struct {
    uint8_t encoded[AI_MAX_ENCODED_SIZE];
    uint16_t length;
    bool overflow;
} aiStreamDecoder_t;

uint32_t aiCrc32c(const uint8_t *data, size_t length);
bool aiSequenceIsNewer(uint32_t candidate, uint32_t previous);
uint16_t aiProtocolSampleDeltaUs(uint32_t sampleTimeUs, uint32_t previousSampleTimeUs, bool previousSampleValid);
void aiProtocolAccelFromBetaflight(const float betaflightAccel[3], float accelOneG, float accelFrd[3]);
uint32_t aiProtocolMakeBootId(uint32_t uid0, uint32_t uid1, uint32_t uid2, uint32_t bootEntropy);
aiProtocolResult_e aiProtocolDecode(const uint8_t *encoded, size_t encodedLength, aiPacket_t *packet);
size_t aiProtocolEncode(uint8_t msgId, uint32_t sequence, uint64_t timestampUs,
    const uint8_t *payload, uint16_t payloadLength, uint8_t *output, size_t outputCapacity);
void aiStreamDecoderInit(aiStreamDecoder_t *decoder);
aiProtocolResult_e aiStreamDecoderPush(aiStreamDecoder_t *decoder, uint8_t byte, aiPacket_t *packet);
