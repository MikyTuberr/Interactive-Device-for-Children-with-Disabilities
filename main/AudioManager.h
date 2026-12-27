#pragma once
#include <stdint.h>
#include "Config.h"

enum class AudioState : uint8_t {
  NOT_CONFIGURED,
  WAITING_BOOT,
  READY,
  FAILED
};

void initAudio(uint8_t initialVolume = AUDIO_DEFAULT_VOLUME);
void updateAudio();
void audioMute();
void audioStop();
void audioSetVolume(uint8_t volume);
uint8_t audioGetVolume();
void audioPlayTrack(uint16_t trackNumber);
bool isAudioReady();
AudioState getAudioState();