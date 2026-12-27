#pragma once
#include <stdint.h>

enum class EncoderId : uint8_t {
  BRIGHTNESS,
  VOLUME
};

using EncoderCallback = void (*)(EncoderId id, int32_t deltaDetents);

void initEncoders();
void pollEncoders(EncoderCallback onDelta);
const char* encoderIdToStr(EncoderId id);