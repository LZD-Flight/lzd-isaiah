#include "platform.h"

#include <math.h>
#include <string.h>

#include "ai/ai_safety.h"

static uint16_t u16(const uint8_t *p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }
static uint32_t u32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static float f32(const uint8_t *p) { float value; memcpy(&value, p, sizeof(value)); return value; }
static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static void error(aiSafetyState_t *s) { if (s->protocolErrors != UINT32_MAX) s->protocolErrors++; }
static void fail(aiSafetyState_t *s, aiFailsafeReason_e reason) { s->failed = true; s->failureReason = reason; }

void aiSafetyInit(aiSafetyState_t *state) { memset(state, 0, sizeof(*state)); }

bool aiSafetyAcceptHeartbeat(aiSafetyState_t *s, const aiPacket_t *p, uint64_t nowUs, bool armed)
{
    if (p->msgId != AI_MSG_ORIN_HEARTBEAT || p->payloadLen != 16 || u32(p->payload + 12) != 0 ||
        (p->payload[5] & ~0x0fU)) { error(s); return false; }
    const uint32_t bootId = u32(p->payload);
    if (!bootId) { error(s); return false; }
    const bool peerRestarted = s->heartbeatSeen && bootId != s->orinBootId;
    if (!peerRestarted && s->heartbeatSeen && !aiSequenceIsNewer(p->sequence, s->lastHeartbeatSeq)) { error(s); return false; }
    if (peerRestarted) {
        s->peerRestarted = true;
        s->ctbrSeen = false;
        s->consecutiveClamps = 0;
        if (armed) fail(s, AI_FAILSAFE_REASON_INVALID_COMMAND);
    }
    s->orinBootId = bootId; s->healthFlags = p->payload[5]; s->lastHeartbeatSeq = p->sequence;
    s->lastHeartbeatRxUs = nowUs; s->clockOffsetUs = (int64_t)(uint64_t)nowUs - (int64_t)p->timestampUs; s->heartbeatSeen = true;
    return true;
}

bool aiSafetyAcceptCtbr(aiSafetyState_t *s, const aiPacket_t *p, uint64_t nowUs)
{
    if (p->msgId != AI_MSG_CTBR_COMMAND || p->payloadLen != 20 || !s->heartbeatSeen ||
        (s->ctbrSeen && !aiSequenceIsNewer(p->sequence, s->lastCtbrSeq)) || u16(p->payload + 16) != 50 ||
        !(u16(p->payload + 18) & 1U) || (u16(p->payload + 18) & ~3U)) { error(s); return false; }
    const int64_t age = (int64_t)(uint64_t)nowUs - ((int64_t)p->timestampUs + s->clockOffsetUs);
    if (age < -5000 || age > 50000) { error(s); return false; }
    float values[4] = { f32(p->payload), f32(p->payload + 4), f32(p->payload + 8), f32(p->payload + 12) };
    for (unsigned i = 0; i < 4; i++) if (!isfinite(values[i])) { error(s); return false; }
    const bool clamped = values[0] < 0 || values[0] > 0.65f || fabsf(values[1]) > 1.0f || fabsf(values[2]) > 1.0f || fabsf(values[3]) > 0.8f;
    s->consecutiveClamps = clamped ? s->consecutiveClamps + 1U : 0U;
    if (clamped) error(s);
    if (s->consecutiveClamps >= 3U) { fail(s, AI_FAILSAFE_REASON_INVALID_COMMAND); return false; }
    s->command.collective = clampf(values[0], 0, 0.65f); s->command.p = clampf(values[1], -1, 1);
    s->command.q = clampf(values[2], -1, 1); s->command.r = clampf(values[3], -0.8f, 0.8f);
    s->command.flags = u16(p->payload + 18); s->command.sequence = p->sequence;
    s->lastCtbrSeq = p->sequence; s->lastCtbrRxUs = nowUs; s->ctbrSeen = true;
    return true;
}

void aiSafetyUpdate(aiSafetyState_t *s, uint64_t nowUs, bool armed, bool active)
{
    if (armed && active && s->ctbrSeen && nowUs - s->lastCtbrRxUs > AI_CTBR_TIMEOUT_US) {
        s->ctbrSeen = false;
        fail(s, AI_FAILSAFE_REASON_CTBR_TIMEOUT);
    }
    if (armed && active && s->heartbeatSeen && nowUs - s->lastHeartbeatRxUs > AI_HEARTBEAT_TIMEOUT_US) {
        s->ctbrSeen = false;
        fail(s, AI_FAILSAFE_REASON_HEARTBEAT_TIMEOUT);
    }
}

void aiSafetyResetDisarmed(aiSafetyState_t *s)
{
    s->failed = false;
    s->peerRestarted = false;
    s->ctbrSeen = false;
    s->consecutiveClamps = 0;
    s->failureReason = AI_FAILSAFE_REASON_NONE;
}

bool aiSafetyMayControl(const aiSafetyState_t *s, uint64_t nowUs, bool armed, bool rcOk, bool autoEnable, bool flightFailsafeActive)
{
    return armed && rcOk && autoEnable && !flightFailsafeActive && !s->failed && s->heartbeatSeen && s->ctbrSeen &&
        (s->healthFlags & 0x0fU) == 0x0fU && nowUs - s->lastCtbrRxUs <= AI_CTBR_TIMEOUT_US &&
        nowUs - s->lastHeartbeatRxUs <= AI_HEARTBEAT_TIMEOUT_US;
}

aiControlSource_e aiSafetyControlSource(bool rcOk, bool flightFailsafeActive, bool companionActive)
{
    if (flightFailsafeActive) return AI_CONTROL_SOURCE_LZD_FAILSAFE;
    if (companionActive) return AI_CONTROL_SOURCE_COMPANION;
    if (rcOk) return AI_CONTROL_SOURCE_RC;
    return AI_CONTROL_SOURCE_NONE;
}
