#include "platform.h"

#include <string.h>

#include "common/axis.h"
#include "common/maths.h"
#include "fc/rc.h"
#include "rx/rx.h"

#include "ai/ai_control.h"

static aiCtbrCommand_t currentCommand;
static bool active;

void aiControlInit(void) { memset(&currentCommand, 0, sizeof(currentCommand)); active = false; }
void aiControlSetCommand(const aiCtbrCommand_t *command) { currentCommand = *command; }
void aiControlSetActive(bool value) { active = value; }
bool aiControlIsActive(void) { return active; }

void aiControlApply(void)
{
    if (!active) return;
    // Companion wire rates are FRD rad/s. Flight-controller rate setpoints are deg/s
    // with matching roll/pitch/yaw signs; motor-off sign tests remain mandatory.
    setSetpointRate(ROLL, currentCommand.p * (180.0f / M_PIf));
    setSetpointRate(PITCH, currentCommand.q * (180.0f / M_PIf));
    setSetpointRate(YAW, currentCommand.r * (180.0f / M_PIf));
    rcCommand[THROTTLE] = PWM_RANGE_MIN + currentCommand.collective * (PWM_RANGE_MAX - PWM_RANGE_MIN);
}
