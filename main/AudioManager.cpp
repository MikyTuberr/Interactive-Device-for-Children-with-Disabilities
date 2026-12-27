#include "AudioManager.h"
#include "Config.h"
#include "Types.h"
#include <Arduino.h>
#include <DFRobotDFPlayerMini.h>

static HardwareSerial dfSerial(2);
static DFRobotDFPlayerMini dfPlayer;

static AudioState audioState    = AudioState::NOT_CONFIGURED;
static uint32_t   audioTimerMs  = 0;
static uint8_t    initAttempts  = 0;

static uint8_t    desiredVolume = AUDIO_DEFAULT_VOLUME;
static uint8_t    sentVolume    = 255;
static uint32_t   lastVolSendMs = 0;

static uint8_t clampVol(uint8_t vol) {
  if (vol < AUDIO_MIN_VOLUME) return AUDIO_MIN_VOLUME;
  if (vol > AUDIO_MAX_VOLUME) return AUDIO_MAX_VOLUME;
  return vol;
}

static void sendVolumeNow(uint8_t vol) {
  vol = clampVol(vol);
  dfPlayer.volume(vol);
  sentVolume    = vol;
  lastVolSendMs = millis();
}

void initAudio(uint8_t initialVolume) {
  desiredVolume = clampVol(initialVolume);
  sentVolume    = 255;

  if (DFPLAYER_RX < 0 || DFPLAYER_TX < 0) {
    audioState = AudioState::NOT_CONFIGURED;
    Serial.println(F("[AUDIO] Skipped (pins disabled)."));
    return;
  }

  dfSerial.begin(9600, SERIAL_8N1, DFPLAYER_RX, DFPLAYER_TX);
  dfPlayer.setTimeOut(AUDIO_SERIAL_TIMEOUT_MS);

  audioState   = AudioState::WAITING_BOOT;
  audioTimerMs = millis();
  initAttempts = 0;

  Serial.printf("[AUDIO] UART2 ready (RX=%d, TX=%d), init vol=%u/%u (%u%%)...\n",
                DFPLAYER_RX, DFPLAYER_TX,
                desiredVolume, AUDIO_MAX_VOLUME,
                audioVolumeToPercent(desiredVolume));
}

void updateAudio() {
  const uint32_t now = millis();

  if (audioState == AudioState::WAITING_BOOT) {
    const uint32_t waitMs = (initAttempts == 0) ? AUDIO_BOOT_DELAY_MS : AUDIO_RETRY_DELAY_MS;
    if (now - audioTimerMs < waitMs) {
      return;
    }

    while (dfSerial.available()) {
      dfSerial.read();
    }

    initAttempts++;
    Serial.printf("[AUDIO] Init attempt %u/%u (doReset=%d)...\n",
                  initAttempts, AUDIO_MAX_INIT_ATTEMPTS,
                  AUDIO_DO_RESET_ON_BEGIN ? 1 : 0);

    if (!dfPlayer.begin(dfSerial, true, AUDIO_DO_RESET_ON_BEGIN)) {
      audioTimerMs = now;
      if (initAttempts >= AUDIO_MAX_INIT_ATTEMPTS) {
        audioState = AudioState::FAILED;
        Serial.println(F("[AUDIO] FAILED - rest of system continues normally."));
      } else {
        Serial.println(F("[AUDIO] No response, retrying later..."));
      }
      return;
    }

    audioState = AudioState::READY;
    const int files = dfPlayer.readFileCounts();
    if (files < 0) {
      Serial.println(F("[AUDIO] DFPlayer OK, but readFileCounts() = -1 (check FAT32 / clone)."));
    } else {
      Serial.printf("[AUDIO] DFPlayer OK. Files on SD: %d\n", files);
    }

    sendVolumeNow(desiredVolume);

    if (AUDIO_PLAY_BOOT_BEEP) {
      audioPlayTrack(AUDIO_TRACK_BOOT);
    } else {
      dfPlayer.stop();
    }
    return;
  }

  if (audioState == AudioState::READY) {
    // Rate-limit UART volume writes during fast encoder rotation
    if (desiredVolume != sentVolume && (now - lastVolSendMs) >= AUDIO_VOL_SEND_INTERVAL_MS) {
      sendVolumeNow(desiredVolume);
    }

    if (dfPlayer.available()) {
      const uint8_t type = dfPlayer.readType();
      const int value    = dfPlayer.read();
      Serial.printf("[AUDIO] Event type=%u val=%d\n", type, value);
    }
  }
}

void audioMute() {
  desiredVolume = 0;
  if (!isAudioReady()) return;
  dfPlayer.stop();
  sendVolumeNow(0);
  dfPlayer.disableDAC();
}

void audioStop() {
  if (!isAudioReady()) return;
  dfPlayer.stop();
}

void audioSetVolume(uint8_t volume) {
  desiredVolume = clampVol(volume);
}

uint8_t audioGetVolume() {
  return desiredVolume;
}

void audioPlayTrack(uint16_t trackNumber) {
  if (!isAudioReady() || trackNumber == 0) return;
  dfPlayer.enableDAC();
  if (AUDIO_USE_MP3_FOLDER) {
    dfPlayer.playMp3Folder(trackNumber);
  } else {
    dfPlayer.play(trackNumber);
  }
}

bool isAudioReady() {
  return audioState == AudioState::READY;
}

AudioState getAudioState() {
  return audioState;
}