#include "EncoderManager.h"
#include "Config.h"
#include <Arduino.h>
#include <soc/gpio_reg.h>
#include <soc/soc.h>

static const DRAM_ATTR int8_t QUAD_TABLE[16] = {
   0, -1,  1,  0,
   1,  0,  0, -1,
  -1,  0,  0,  1,
   0,  1, -1,  0
};

struct EncoderContext {
  const EncoderId id;
  const int8_t clkPin;
  const int8_t dtPin;
  const bool invert;
  volatile uint8_t prevState;
  volatile int32_t stepAccum;
  bool enabled;
};

static EncoderContext encoders[] = {
  {EncoderId::BRIGHTNESS, ENC_BRIGHT_CLK_PIN, ENC_BRIGHT_DT_PIN, ENC_BRIGHT_INVERT, 0, 0, false},
  {EncoderId::VOLUME,     ENC_VOL_CLK_PIN,    ENC_VOL_DT_PIN,    ENC_VOL_INVERT,    0, 0, false}
};

static constexpr size_t ENCODER_COUNT = sizeof(encoders) / sizeof(encoders[0]);
static portMUX_TYPE encMux = portMUX_INITIALIZER_UNLOCKED;

static inline uint8_t IRAM_ATTR fastReadPin(uint8_t pin) {
  if (pin < 32) {
    return (REG_READ(GPIO_IN_REG) >> pin) & 0x1U;
  }
  return (REG_READ(GPIO_IN1_REG) >> (pin - 32)) & 0x1U;
}

static uint8_t IRAM_ATTR readEncoderState(const EncoderContext& ctx) {
  const uint8_t a = fastReadPin(static_cast<uint8_t>(ctx.clkPin));
  const uint8_t b = fastReadPin(static_cast<uint8_t>(ctx.dtPin));
  return static_cast<uint8_t>((a << 1) | b);
}

static void IRAM_ATTR encoderIsr(void* arg) {
  auto* ctx = static_cast<EncoderContext*>(arg);
  const uint8_t currState = readEncoderState(*ctx);

  portENTER_CRITICAL_ISR(&encMux);
  const uint8_t transition = static_cast<uint8_t>((ctx->prevState << 2) | currState);
  ctx->prevState = currState;
  ctx->stepAccum += QUAD_TABLE[transition];
  portEXIT_CRITICAL_ISR(&encMux);
}

void initEncoders() {
  for (size_t i = 0; i < ENCODER_COUNT; i++) {
    EncoderContext& ctx = encoders[i];
    if (ctx.clkPin < 0 || ctx.dtPin < 0) {
      Serial.printf("[ENC] %s disabled.\n", encoderIdToStr(ctx.id));
      continue;
    }

    const int clkInt = digitalPinToInterrupt(ctx.clkPin);
    const int dtInt  = digitalPinToInterrupt(ctx.dtPin);
    if (clkInt == NOT_AN_INTERRUPT || dtInt == NOT_AN_INTERRUPT) {
      Serial.printf("[ENC] ERROR: %s invalid interrupt pin (CLK=%d DT=%d).\n",
                    encoderIdToStr(ctx.id), ctx.clkPin, ctx.dtPin);
      continue;
    }

    pinMode(ctx.clkPin, INPUT);
    pinMode(ctx.dtPin, INPUT);

    ctx.prevState = readEncoderState(ctx);
    ctx.stepAccum = 0;

    attachInterruptArg(clkInt, encoderIsr, &ctx, CHANGE);
    attachInterruptArg(dtInt,  encoderIsr, &ctx, CHANGE);
    ctx.enabled = true;

    Serial.printf("[ENC] %s ready (CLK=GPIO%d DT=GPIO%d invert=%d).\n",
                  encoderIdToStr(ctx.id), ctx.clkPin, ctx.dtPin, ctx.invert ? 1 : 0);
  }
}

void pollEncoders(EncoderCallback onDelta) {
  for (size_t i = 0; i < ENCODER_COUNT; i++) {
    EncoderContext& ctx = encoders[i];
    if (!ctx.enabled) {
      continue;
    }

    int32_t detents = 0;
    portENTER_CRITICAL(&encMux);
    const int32_t steps = ctx.stepAccum;
    detents = steps / ENC_STEPS_PER_DETENT;
    if (detents != 0) {
      ctx.stepAccum = steps - (detents * ENC_STEPS_PER_DETENT);
    }
    portEXIT_CRITICAL(&encMux);

    if (detents == 0) {
      continue;
    }

    if (ctx.invert) {
      detents = -detents;
    }

    if (onDelta) {
      onDelta(ctx.id, detents);
    }
  }
}

const char* encoderIdToStr(EncoderId id) {
  switch (id) {
    case EncoderId::BRIGHTNESS: return "BRIGHTNESS";
    case EncoderId::VOLUME:     return "VOLUME";
    default:                    return "UNKNOWN";
  }
}