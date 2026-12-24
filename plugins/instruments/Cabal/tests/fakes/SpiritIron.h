#pragma once
#include "FakeSpirit.h"
#define CNC_FAKE_Iron 1
namespace cnc { using SpiritIron = FakeSpirit<1, acStrike | acExcite | acFM | acBody>; }
