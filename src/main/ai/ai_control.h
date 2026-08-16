#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "ai/ai_safety.h"

void aiControlInit(void);
void aiControlSetCommand(const aiCtbrCommand_t *command);
void aiControlSetActive(bool active);
bool aiControlIsActive(void);
void aiControlApply(void);

