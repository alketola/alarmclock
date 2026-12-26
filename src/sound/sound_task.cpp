#include "sound_task.h"
#include <Arduino.h>
#include <ESP_I2S.h>
#include "tone.h"
#include "wavegen.h"
#include "../bus/bus.h"
#include "../config.h"

namespace {
constexpr int FREQUENCY_HZ = 2200;
constexpr int AMPLITUDE = 32000;
constexpr int SAMPLE_RATE = 48000;
constexpr int VOLUME_PERCENT = 80;
}

void soundTask(void*) {
  static I2SClass i2s;
  static SawtoothGen wave(FREQUENCY_HZ, SAMPLE_RATE, AMPLITUDE);
  static Envelope envelope(5, 30, 5, 40, 400);
  static Tone ding(&wave, &envelope, VOLUME_PERCENT);

  i2s.setPins(PIN_I2S_BCLK, PIN_I2S_LRC, PIN_I2S_DIN);
  bool ready = i2s.begin(I2S_MODE_STD, SAMPLE_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  if (!ready) Serial.println("I2S init failed, alarm will be silent");

  bool ringing = false;
  Msg msg;
  for (;;) {
    // While ringing, the wait is the pause between two ding-dings.
    if (bus_receive(ACT_SOUND, msg, ringing ? pdMS_TO_TICKS(2000) : portMAX_DELAY)) {
      if (msg.type == MSG_SOUND_START) ringing = true;
      if (msg.type == MSG_SOUND_STOP) ringing = false;
    }
    if (ringing && ready) {
      ding.play(i2s);
      vTaskDelay(pdMS_TO_TICKS(100));
      ding.play(i2s);
    }
  }
}
