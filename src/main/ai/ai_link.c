#include "platform.h"

#include "ai/ai_link.h"

#ifdef USE_AI_COMPANION

#include <string.h>

#include "common/axis.h"
#include "drivers/accgyro/accgyro.h"
#include "drivers/serial.h"
#include "drivers/system.h"
#include "drivers/time.h"
#include "drivers/motor.h"
#include "fc/rc_modes.h"
#include "fc/runtime_config.h"
#include "flight/failsafe.h"
#include "flight/imu.h"
#include "flight/mixer.h"
#include "io/serial.h"
#include "rx/rx.h"
#include "sensors/acceleration.h"
#include "sensors/battery.h"
#include "sensors/gyro.h"
#include "sensors/sensors.h"

#include "ai/ai_control.h"
#include "ai/ai_protocol.h"
#include "ai/ai_safety.h"

#define AI_BAUDRATE 1000000U
#define AI_STATUS_PERIOD_US 50000U

static serialPort_t *port;
static aiStreamDecoder_t decoder;
static aiSafetyState_t safety;
static uint32_t txSequence[2];
static uint32_t lastImuTxUs, lastStatusTxUs;
static uint32_t previousImuSampleTimeUs;
static bool previousImuSampleValid;
static uint32_t lastClockUs;
static uint64_t clockHighUs;
static uint32_t h7BootId;
static bool autoEnableWasHigh;
static bool authorityRevoked;

static uint64_t extendTime(uint32_t nowUs)
{
    if (nowUs < lastClockUs) clockHighUs += 1ULL << 32;
    lastClockUs = nowUs;
    return clockHighUs | nowUs;
}

static void put16(uint8_t *p, uint16_t v) { p[0] = v; p[1] = v >> 8; }
static void put32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static void putFloat(uint8_t *p, float v) { memcpy(p, &v, sizeof(v)); }

static void transmit(uint8_t id, uint32_t sequence, uint64_t timestamp, const uint8_t *payload, uint16_t length)
{
    uint8_t frame[AI_MAX_ENCODED_SIZE];
    const size_t frameLength = aiProtocolEncode(id, sequence, timestamp, payload, length, frame, sizeof(frame));
    if (frameLength && serialTxBytesFree(port) >= frameLength) serialWriteBuf(port, frame, frameLength);
}

static void sendImu(uint64_t sampleTimeUs, uint16_t sampleDtUs)
{
    uint8_t payload[44] = {0}; quaternion q; getQuaternion(&q);
    for (unsigned i = 0; i < 3; i++) putFloat(payload + i * 4, gyro.gyroADCf[i] * (M_PIf / 180.0f));
    float accelFrd[3]; aiProtocolAccelFromBetaflight(acc.accADC, acc.dev.acc_1G, accelFrd);
    for (unsigned i = 0; i < 3; i++) putFloat(payload + 12 + i * 4, accelFrd[i]);
    putFloat(payload + 24, q.w); putFloat(payload + 28, q.x); putFloat(payload + 32, q.y); putFloat(payload + 36, q.z);
    put16(payload + 40, sampleDtUs); put16(payload + 42, acc.dev.acc_1G ? 7U : 5U);
    transmit(AI_MSG_IMU_SAMPLE, txSequence[1]++, sampleTimeUs, payload, sizeof(payload));
}

static void sendStatus(uint64_t nowUs)
{
    uint8_t payload[32] = {0}; uint32_t flags = 0;
    const bool armed = ARMING_FLAG(ARMED);
    const bool rcOk = failsafeIsReceivingRxData();
    const bool flightFailsafeActive = failsafeIsActive();
    const bool autoEnable = IS_RC_MODE_ACTIVE(BOXUSER2);
    const bool companionActive = aiControlIsActive();
    const bool companionLinkOk = safety.heartbeatSeen && !safety.failed && nowUs - safety.lastHeartbeatRxUs <= AI_HEARTBEAT_TIMEOUT_US;
    const bool imuOk = sensors(SENSOR_GYRO) && gyroIsCalibrationComplete() && !gyroOverflowDetected();
    const bool motorOutputEnabled = armed && motorIsEnabled();
    if (armed) flags |= 1U;
    // Betaflight 4.5.2 has no general, trustworthy landed state. Bit 1 stays clear.
    if (rcOk) flags |= 1U << 2;
    if (IS_RC_MODE_ACTIVE(BOXARM)) flags |= 1U << 3;
    if (autoEnable) flags |= 1U << 4;
    if (companionLinkOk) flags |= 1U << 5;
    if (companionActive) flags |= 1U << 6;
    if (flightFailsafeActive) flags |= 1U << 7;
    if (imuOk) flags |= 1U << 8;
    if (getBatteryState() == BATTERY_OK) flags |= 1U << 9;
    put32(payload, h7BootId); put32(payload + 4, flags);
    payload[10] = aiSafetyControlSource(rcOk, flightFailsafeActive, companionActive);
    // Betaflight 4.5.2 exposes active state but not an authoritative cause.
    // PHASE1A_FINAL uses zero as NONE when inactive and UNKNOWN when active.
    payload[11] = AI_FAILSAFE_REASON_NONE;
    putFloat(payload + 12, getBatteryVoltage() / 100.0f);
    putFloat(payload + 16, motorOutputEnabled ? mixerGetThrottle() : 0.0f);
    put32(payload + 20, safety.lastCtbrSeq);
    put32(payload + 24, ((uint32_t)nowUs - (uint32_t)rxFrameTimeUs()) / 1000U);
    put32(payload + 28, safety.protocolErrors);
    transmit(AI_MSG_H7_STATUS, txSequence[0]++, nowUs, payload, sizeof(payload));
}

void aiLinkInit(void)
{
    aiStreamDecoderInit(&decoder); aiSafetyInit(&safety); aiControlInit();
    lastImuTxUs = 0;
    previousImuSampleTimeUs = 0;
    previousImuSampleValid = false;
    h7BootId = aiProtocolMakeBootId(U_ID_0, U_ID_1, U_ID_2, getCycleCounter() ^ (uint32_t)micros());
    port = openSerialPort(SERIAL_PORT_UART4, FUNCTION_NONE, NULL, NULL, AI_BAUDRATE, MODE_RXTX, SERIAL_NOT_INVERTED);
}

void aiLinkProcess(timeUs_t currentTimeUs)
{
    if (!port) return;
    const uint64_t nowUs64 = extendTime(currentTimeUs);
    aiPacket_t packet;
    while (serialRxBytesWaiting(port)) {
        const aiProtocolResult_e result = aiStreamDecoderPush(&decoder, serialRead(port), &packet);
        if (result == AI_PROTOCOL_OK) {
            if (packet.msgId == AI_MSG_ORIN_HEARTBEAT) aiSafetyAcceptHeartbeat(&safety, &packet, nowUs64, ARMING_FLAG(ARMED));
            else if (packet.msgId == AI_MSG_CTBR_COMMAND) aiSafetyAcceptCtbr(&safety, &packet, nowUs64);
        } else if (result != AI_PROTOCOL_INCOMPLETE) safety.protocolErrors++;
    }
    if (currentTimeUs - lastImuTxUs >= AI_PHASE1_IMU_NOMINAL_PERIOD_US) {
        const uint16_t sampleDtUs = aiProtocolSampleDeltaUs(currentTimeUs, previousImuSampleTimeUs, previousImuSampleValid);
        lastImuTxUs = currentTimeUs;
        previousImuSampleTimeUs = currentTimeUs;
        previousImuSampleValid = true;
        sendImu(nowUs64, sampleDtUs);
    }
    if (currentTimeUs - lastStatusTxUs >= AI_STATUS_PERIOD_US) { lastStatusTxUs = currentTimeUs; sendStatus(nowUs64); }
}

void aiLinkApplyControl(timeUs_t currentTimeUs)
{
    const uint64_t nowUs64 = extendTime(currentTimeUs);
    const bool rcOk = failsafeIsReceivingRxData();
    const bool autoEnable = IS_RC_MODE_ACTIVE(BOXUSER2);
    const bool armed = ARMING_FLAG(ARMED);
    const bool flightFailsafeActive = failsafeIsActive();
    if (armed && autoEnableWasHigh && !autoEnable) authorityRevoked = true;
    if (!armed && !autoEnable) { authorityRevoked = false; aiSafetyResetDisarmed(&safety); }
    autoEnableWasHigh = autoEnable;
    aiSafetyUpdate(&safety, nowUs64, armed, aiControlIsActive());
    const bool mayControl = !authorityRevoked && aiSafetyMayControl(&safety, nowUs64, armed, rcOk, autoEnable, flightFailsafeActive);
    aiControlSetActive(mayControl);
    if (mayControl) { aiControlSetCommand(&safety.command); aiControlApply(); }
}

#else
void aiLinkInit(void) {}
void aiLinkProcess(timeUs_t currentTimeUs) { UNUSED(currentTimeUs); }
void aiLinkApplyControl(timeUs_t currentTimeUs) { UNUSED(currentTimeUs); }
#endif
