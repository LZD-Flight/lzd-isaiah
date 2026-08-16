#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "ai/ai_protocol.h"

#define AI_CTBR_TIMEOUT_US 100000U
#define AI_HEARTBEAT_TIMEOUT_US 300000U

typedef enum {
    AI_FAILSAFE_REASON_NONE = 0,
    AI_FAILSAFE_REASON_RC_LOSS = 1,
    AI_FAILSAFE_REASON_CTBR_TIMEOUT = 2,
    AI_FAILSAFE_REASON_HEARTBEAT_TIMEOUT = 3,
    AI_FAILSAFE_REASON_INVALID_COMMAND = 4,
    AI_FAILSAFE_REASON_H7_FAULT = 5,
} aiFailsafeReason_e;

typedef enum {
    AI_CONTROL_SOURCE_NONE = 0,
    AI_CONTROL_SOURCE_RC = 1,
    AI_CONTROL_SOURCE_COMPANION = 2,
    AI_CONTROL_SOURCE_LZD_FAILSAFE = 3,
} aiControlSource_e;

typedef struct { float collective, p, q, r; uint16_t flags; uint32_t sequence; } aiCtbrCommand_t;
typedef struct {
    bool heartbeatSeen, ctbrSeen, failed, peerRestarted;
    uint32_t orinBootId, lastHeartbeatSeq, lastCtbrSeq;
    uint64_t lastHeartbeatRxUs, lastCtbrRxUs;
    int64_t clockOffsetUs;
    uint8_t healthFlags, consecutiveClamps, failureReason;
    uint32_t protocolErrors;
    aiCtbrCommand_t command;
} aiSafetyState_t;

void aiSafetyInit(aiSafetyState_t *state);
bool aiSafetyAcceptHeartbeat(aiSafetyState_t *state, const aiPacket_t *packet, uint64_t nowUs, bool armed);
bool aiSafetyAcceptCtbr(aiSafetyState_t *state, const aiPacket_t *packet, uint64_t nowUs);
void aiSafetyUpdate(aiSafetyState_t *state, uint64_t nowUs, bool armed, bool companionActive);
void aiSafetyResetDisarmed(aiSafetyState_t *state);
bool aiSafetyMayControl(const aiSafetyState_t *state, uint64_t nowUs, bool armed, bool rcLinkOk, bool autoEnable, bool flightFailsafeActive);
aiControlSource_e aiSafetyControlSource(bool rcLinkOk, bool flightFailsafeActive, bool companionActive);
