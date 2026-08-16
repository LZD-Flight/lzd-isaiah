#include <cmath>
#include <cstring>
#include <string>
#include <vector>

extern "C" {
#include "ai/ai_protocol.h"
#include "ai/ai_safety.h"
}

#include "gtest/gtest.h"

static void put16(uint8_t *p, uint16_t v) { p[0] = v; p[1] = v >> 8; }
static void put32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static void putf(uint8_t *p, float v) { memcpy(p, &v, 4); }

static std::vector<uint8_t> hexBytes(const char *hex)
{
    std::vector<uint8_t> bytes;
    for (size_t i = 0; hex[i] && hex[i + 1]; i += 2) {
        const std::string byte(hex + i, 2);
        bytes.push_back(static_cast<uint8_t>(std::stoul(byte, nullptr, 16)));
    }
    return bytes;
}

static void expectGolden(uint8_t msgId, uint32_t sequence, uint64_t timestamp,
    const uint8_t *payload, uint16_t payloadLength, const char *expectedHex)
{
    const std::vector<uint8_t> expected = hexBytes(expectedHex);
    uint8_t actual[AI_MAX_ENCODED_SIZE]{};
    const size_t actualLength = aiProtocolEncode(msgId, sequence, timestamp, payload, payloadLength, actual, sizeof(actual));
    ASSERT_EQ(expected.size(), actualLength);
    EXPECT_EQ(0, memcmp(expected.data(), actual, actualLength));

    aiPacket_t decoded{};
    ASSERT_EQ(AI_PROTOCOL_OK, aiProtocolDecode(expected.data(), expected.size() - 1U, &decoded));
    EXPECT_EQ(msgId, decoded.msgId);
    EXPECT_EQ(sequence, decoded.sequence);
    EXPECT_EQ(timestamp, decoded.timestampUs);
    EXPECT_EQ(payloadLength, decoded.payloadLen);
    EXPECT_EQ(0, memcmp(payload, decoded.payload, payloadLength));
}

static aiPacket_t heartbeat(uint32_t seq, uint64_t timestamp, uint32_t boot = 7)
{
    aiPacket_t p{}; p.msgId = AI_MSG_ORIN_HEARTBEAT; p.payloadLen = 16; p.sequence = seq; p.timestampUs = timestamp;
    put32(p.payload, boot); p.payload[5] = 0x0f; return p;
}

static aiPacket_t ctbr(uint32_t seq, uint64_t timestamp, float collective=.4f, float pRate=.1f)
{
    aiPacket_t p{}; p.msgId = AI_MSG_CTBR_COMMAND; p.payloadLen = 20; p.sequence = seq; p.timestampUs = timestamp;
    putf(p.payload, collective); putf(p.payload + 4, pRate); putf(p.payload + 8, -.2f); putf(p.payload + 12, .3f);
    put16(p.payload + 16, 50); put16(p.payload + 18, 1); return p;
}

TEST(AiProtocol, Crc32cKnownVector)
{
    const uint8_t value[] = "123456789";
    EXPECT_EQ(0xE3069283U, aiCrc32c(value, 9));
}

TEST(AiProtocol, EncodeDecodeRoundTripAndCrcRejection)
{
    uint8_t payload[20]{}; putf(payload, .4f); put16(payload + 16, 50); put16(payload + 18, 1);
    uint8_t frame[AI_MAX_ENCODED_SIZE];
    size_t length = aiProtocolEncode(AI_MSG_CTBR_COMMAND, 99, 123456, payload, sizeof(payload), frame, sizeof(frame));
    ASSERT_GT(length, 1U); aiPacket_t decoded{};
    EXPECT_EQ(AI_PROTOCOL_OK, aiProtocolDecode(frame, length - 1, &decoded));
    EXPECT_EQ(99U, decoded.sequence); EXPECT_EQ(123456U, decoded.timestampUs); EXPECT_EQ(20U, decoded.payloadLen);
    frame[length - 2] ^= 0x80;
    EXPECT_EQ(AI_PROTOCOL_ERR_CRC, aiProtocolDecode(frame, length - 1, &decoded));
}

TEST(AiProtocol, StreamRecoversAfterOverflow)
{
    aiStreamDecoder_t decoder; aiStreamDecoderInit(&decoder); aiPacket_t packet{};
    for (unsigned i = 0; i < AI_MAX_ENCODED_SIZE + 3; i++) EXPECT_EQ(AI_PROTOCOL_INCOMPLETE, aiStreamDecoderPush(&decoder, 1, &packet));
    EXPECT_EQ(AI_PROTOCOL_ERR_OVERFLOW, aiStreamDecoderPush(&decoder, 0, &packet));
}

TEST(AiProtocol, Phase1aFinalGoldenVectors)
{
    const aiProtocolIdentity_t *identity = aiProtocolGetIdentity();
    EXPECT_EQ(AI_PROTOCOL_IDENTITY_MANIFEST_VERSION, identity->manifestVersion);
    EXPECT_EQ(AI_PROTOCOL_VERSION, identity->protocolVersion);
    EXPECT_EQ(0, memcmp(AI_PROTOCOL_REVISION, (const void *)identity->protocolRevision, sizeof(AI_PROTOCOL_REVISION)));

    uint8_t heartbeatPayload[16]{};
    put32(heartbeatPayload, 0x11223344U); heartbeatPayload[4] = 1; heartbeatPayload[5] = 0x0f;
    put16(heartbeatPayload + 6, 2); put32(heartbeatPayload + 8, 25);
    expectGolden(AI_MSG_ORIN_HEARTBEAT, 0x01020304U, 0x0000010203040506ULL,
        heartbeatPayload, sizeof(heartbeatPayload),
        "064c5a01011001010b04030201060504030201010844332211010f02021901010101010105c7c08fce00");

    uint8_t ctbrPayload[20]{};
    putf(ctbrPayload, .25f); putf(ctbrPayload + 4, .1f); putf(ctbrPayload + 8, -.2f); putf(ctbrPayload + 12, .3f);
    put16(ctbrPayload + 16, 50); put16(ctbrPayload + 18, 1);
    expectGolden(AI_MSG_CTBR_COMMAND, 0x01020305U, 0x0000010203040600ULL,
        ctbrPayload, sizeof(ctbrPayload),
        "064c5a0102140101050503020106060403020101010110803ecdcccc3dcdcc4cbe9a99993e32020105e3cb751800");

    uint8_t statusPayload[32]{};
    put32(statusPayload, 0x55667788U); put32(statusPayload + 4, 0x0000037dU);
    statusPayload[10] = 2; putf(statusPayload + 12, 16.0f); putf(statusPayload + 16, .4f);
    put32(statusPayload + 20, 9); put32(statusPayload + 24, 5);
    expectGolden(AI_MSG_H7_STATUS, 0x01020306U, 0x0000010203040700ULL,
        statusPayload, sizeof(statusPayload),
        "064c5a018120010105060302010607040302010107887766557d0301010102020101088041cdcccc3e0901010205010101010101058ec4823000");

    uint8_t imuPayload[44]{};
    putf(imuPayload, .1f); putf(imuPayload + 4, -.2f); putf(imuPayload + 8, .3f);
    putf(imuPayload + 12, 0.0f); putf(imuPayload + 16, 0.0f); putf(imuPayload + 20, -9.80665f);
    putf(imuPayload + 24, 1.0f); put16(imuPayload + 40, 4000); put16(imuPayload + 42, 7);
    expectGolden(AI_MSG_IMU_SAMPLE, 0x01020307U, 0x0000010203040800ULL,
        imuPayload, sizeof(imuPayload),
        "064c5a01822c01010507030201060804030201010dcdcccc3dcdcc4cbe9a99993e01010101010101050ae81cc10103803f010101010101010101010104a00f070554b3047800");
}

TEST(AiProtocol, RejectsGoldenVectorWithDifferentHeaderVersion)
{
    std::vector<uint8_t> frame = hexBytes(
        "064c5a01011001010b04030201060504030201010844332211010f02021901010101010105c7c08fce00");
    frame[3] = 2;
    aiPacket_t decoded{};
    EXPECT_EQ(AI_PROTOCOL_ERR_VERSION, aiProtocolDecode(frame.data(), frame.size() - 1U, &decoded));
}

TEST(AiProtocol, ConvertsBetaflightGravityVectorToFrdSpecificForce)
{
    constexpr float oneG = 2048.0f;
    const struct { float bf[3]; float expected[3]; } cases[] = {
        {{0, 0, oneG}, {0, 0, -9.80665f}},       // level
        {{oneG, 0, 0}, {-9.80665f, 0, 0}},       // nose down / forward axis down
        {{-oneG, 0, 0}, {9.80665f, 0, 0}},       // nose up
        {{0, oneG, 0}, {0, -9.80665f, 0}},       // right wing down
        {{0, -oneG, 0}, {0, 9.80665f, 0}},       // left wing down
    };
    for (const auto &c : cases) {
        float actual[3]; aiProtocolAccelFromBetaflight(c.bf, oneG, actual);
        for (unsigned axis = 0; axis < 3; axis++) EXPECT_NEAR(c.expected[axis], actual[axis], 1e-5f);
    }
}

TEST(AiProtocol, BootIdentifierUsesSessionEntropy)
{
    const uint32_t first = aiProtocolMakeBootId(1, 2, 3, 4);
    EXPECT_NE(0U, first);
    EXPECT_NE(first, aiProtocolMakeBootId(1, 2, 3, 5));
}

TEST(AiProtocol, Phase1ImuUsesActualSampleDelta)
{
    EXPECT_EQ(250U, AI_PHASE1_IMU_NOMINAL_RATE_HZ);
    EXPECT_EQ(4000U, AI_PHASE1_IMU_NOMINAL_PERIOD_US);
    EXPECT_EQ(AI_IMU_SAMPLE_DT_UNAVAILABLE, aiProtocolSampleDeltaUs(100000U, 0U, false));
    EXPECT_EQ(3975U, aiProtocolSampleDeltaUs(103975U, 100000U, true));
    EXPECT_EQ(4125U, aiProtocolSampleDeltaUs(108100U, 103975U, true));
    EXPECT_EQ(AI_IMU_SAMPLE_DT_UNAVAILABLE, aiProtocolSampleDeltaUs(200000U, 100000U, true));
    EXPECT_EQ(32U, aiProtocolSampleDeltaUs(16U, UINT32_MAX - 15U, true));
}

TEST(AiSafety, RejectsReplayTimestampAndNonfinite)
{
    aiSafetyState_t s; aiSafetyInit(&s); auto hb = heartbeat(1, 1000000);
    ASSERT_TRUE(aiSafetyAcceptHeartbeat(&s, &hb, 1010000, false));
    auto command = ctbr(1, 1005000); EXPECT_TRUE(aiSafetyAcceptCtbr(&s, &command, 1015000));
    EXPECT_FALSE(aiSafetyAcceptCtbr(&s, &command, 1016000));
    command = ctbr(2, 900000); EXPECT_FALSE(aiSafetyAcceptCtbr(&s, &command, 1016000));
    command = ctbr(2, 1006000, NAN); EXPECT_FALSE(aiSafetyAcceptCtbr(&s, &command, 1016000));
}

TEST(AiSafety, ClampsAndTripsOnThirdConsecutiveViolation)
{
    aiSafetyState_t s; aiSafetyInit(&s); auto hb = heartbeat(1, 1000000);
    ASSERT_TRUE(aiSafetyAcceptHeartbeat(&s, &hb, 1000000, false));
    for (uint32_t seq = 1; seq <= 2; seq++) {
        auto command = ctbr(seq, 1000000 + seq, .9f, 2.0f);
        EXPECT_TRUE(aiSafetyAcceptCtbr(&s, &command, 1000000 + seq));
        EXPECT_FLOAT_EQ(.65f, s.command.collective); EXPECT_FLOAT_EQ(1.0f, s.command.p);
    }
    auto third = ctbr(3, 1000003, .9f, 2.0f);
    EXPECT_FALSE(aiSafetyAcceptCtbr(&s, &third, 1000003)); EXPECT_TRUE(s.failed);
}

TEST(AiSafety, CommandAndHeartbeatTimeoutsDoNotRefreshEachOther)
{
    aiSafetyState_t s; aiSafetyInit(&s); auto hb = heartbeat(1, 1000000);
    ASSERT_TRUE(aiSafetyAcceptHeartbeat(&s, &hb, 1000000, false)); auto command = ctbr(1, 1000000);
    ASSERT_TRUE(aiSafetyAcceptCtbr(&s, &command, 1000000));
    EXPECT_TRUE(aiSafetyMayControl(&s, 1050000, true, true, true, false));
    auto newerHeartbeat = heartbeat(2, 1100001); ASSERT_TRUE(aiSafetyAcceptHeartbeat(&s, &newerHeartbeat, 1100001, true));
    aiSafetyUpdate(&s, 1100001, true, true); EXPECT_TRUE(s.failed);
}

TEST(AiSafety, BootChangeWhileArmedFailsAndRevokesCtbr)
{
    aiSafetyState_t s; aiSafetyInit(&s); auto hb = heartbeat(1, 1000, 1); ASSERT_TRUE(aiSafetyAcceptHeartbeat(&s, &hb, 1000, false));
    auto command = ctbr(1, 1000); ASSERT_TRUE(aiSafetyAcceptCtbr(&s, &command, 1000));
    hb = heartbeat(0, 2000, 2); ASSERT_TRUE(aiSafetyAcceptHeartbeat(&s, &hb, 2000, true));
    EXPECT_TRUE(s.failed); EXPECT_TRUE(s.peerRestarted); EXPECT_FALSE(s.ctbrSeen);
    EXPECT_EQ(AI_FAILSAFE_REASON_INVALID_COMMAND, s.failureReason);
}


TEST(AiSafety, PriorityDisarmTakeoverFailsafeThenAi)
{
    aiSafetyState_t s; aiSafetyInit(&s); auto hb = heartbeat(1, 1000); ASSERT_TRUE(aiSafetyAcceptHeartbeat(&s, &hb, 1000, false));
    auto command = ctbr(1, 1000); ASSERT_TRUE(aiSafetyAcceptCtbr(&s, &command, 1000));
    EXPECT_FALSE(aiSafetyMayControl(&s, 1000, false, true, true, false)); // RC DISARM
    EXPECT_FALSE(aiSafetyMayControl(&s, 1000, true, true, false, false)); // RC takeover
    EXPECT_FALSE(aiSafetyMayControl(&s, 1000, true, false, true, true));  // BF failsafe
    EXPECT_TRUE(aiSafetyMayControl(&s, 1000, true, true, true, false));   // AI last
}

TEST(AiSafety, TimeoutInvalidatesCommandAndDisarmCycleClearsLatch)
{
    aiSafetyState_t s; aiSafetyInit(&s); auto hb = heartbeat(1, 1000); ASSERT_TRUE(aiSafetyAcceptHeartbeat(&s, &hb, 1000, false));
    auto command = ctbr(1, 1000); ASSERT_TRUE(aiSafetyAcceptCtbr(&s, &command, 1000));
    aiSafetyUpdate(&s, 101001, true, true);
    EXPECT_TRUE(s.failed); EXPECT_EQ(AI_FAILSAFE_REASON_CTBR_TIMEOUT, s.failureReason);
    EXPECT_FALSE(s.ctbrSeen);
    EXPECT_FALSE(aiSafetyMayControl(&s, 101001, true, true, true, false));
    aiSafetyResetDisarmed(&s);
    EXPECT_FALSE(s.failed); EXPECT_FALSE(s.ctbrSeen);
}
