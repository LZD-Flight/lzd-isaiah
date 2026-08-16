#pragma once

#include "common/time.h"

void aiLinkInit(void);
void aiLinkProcess(timeUs_t currentTimeUs);
void aiLinkApplyControl(timeUs_t currentTimeUs);

