#include "PicoProtoShield.h"
#include <I2S.h> //for sending sound to the speaker amplifier

//The speaker's amplifier wants a steady stream of numbers that say where the speaker should be, 32000 times a
//second. That would keep a sketch very busy, so an interrupt does it: whenever a block of numbers has been
//played, fillSpeaker() works out some more.

#define SPEAKER_SAMPLE_RATE 32000
#define SPEAKER_BLOCK 128          //numbers in one block, so 4 ms of sound
#define SPEAKER_BLOCKS 4
#define SPEAKER_LOUDEST 16000      //half of what the amplifier can do, to go easy on a small speaker
#define SPEAKER_FADE 100           //how fast a note can get louder or softer. Sudden changes make a click
#define SPEAKER_LOWEST 30.0f       //Hz
#define SPEAKER_HIGHEST 4000.0f    //Hz
#define SPEAKER_START_VOLUME 50
#define PLAY_FOREVER 0xFFFFFFFF
#define WAVE_SIZE 256

static I2S *s_speaker = NULL;
static int16_t s_wave[WAVE_SIZE]; //the shape of one wave

//Shared with the interrupt
static volatile uint32_t s_step = 0;        //how far to move along the wave each time. A whole wave is 2^32
static volatile uint32_t s_samplesLeft = 0; //how much of the note is still to play
static volatile bool s_isRest = true;
static volatile int s_volume = SPEAKER_LOUDEST * SPEAKER_START_VOLUME / 100 * SPEAKER_START_VOLUME / 100;

static void __not_in_flash_func(fillSpeaker)() {
  static uint32_t position = 0; //where we are along the wave
  static int level = 0;         //how loud it is right now
  uint32_t block[SPEAKER_BLOCK];

  while(s_speaker->availableForWrite() >= (int)sizeof(block)) {
    for(int i = 0; i < SPEAKER_BLOCK; i++) {
      int target = (s_samplesLeft > 0 && !s_isRest) ? s_volume : 0;
      if(s_samplesLeft > 0 && s_samplesLeft != PLAY_FOREVER)
        s_samplesLeft = s_samplesLeft - 1;

      if(level < target)
        level = min(level + SPEAKER_FADE, target);
      else
        level = max(level - SPEAKER_FADE, target);

      int sample = s_wave[position >> 24] * level / 32768;
      position += s_step;
      block[i] = ((uint32_t)sample << 16) | (sample & 0xFFFF); //the same for left and right
    }
    s_speaker->write((const uint8_t *)block, sizeof(block));
  }
}

static void makeWave() {
  //A plain sine wave is hard to hear on a small speaker. Adding waves that are 2, 3, and 4 times faster
  //gives a fuller sound, more like a real instrument.
  float wave[WAVE_SIZE], highest = 0;
  for(int i = 0; i < WAVE_SIZE; i++) {
    float angle = i * TWO_PI / WAVE_SIZE;
    wave[i] = sinf(angle) + sinf(2 * angle) / 2 + sinf(3 * angle) / 3 + sinf(4 * angle) / 4;
    highest = max(highest, fabsf(wave[i]));
  }
  for(int i = 0; i < WAVE_SIZE; i++)
    s_wave[i] = wave[i] * 32767 / highest;
}

static void playNote(float hz, uint32_t samples) {
  bool isRest = !(hz > 0);
  uint32_t step = constrain(hz, SPEAKER_LOWEST, SPEAKER_HIGHEST) * (4294967296.0f / SPEAKER_SAMPLE_RATE);

  //Change everything at once, so the interrupt never sees half of a new note
  uint32_t interruptState = save_and_disable_interrupts();
  if(!isRest)
    s_step = step; //a rest keeps the old pitch, for the end of the last note to fade away with
  s_isRest = isRest;
  s_samplesLeft = samples;
  restore_interrupts(interruptState);
}

static bool startSpeaker(byte bclk, byte data) {
  if(s_speaker)
    return true;

  makeWave();
  I2S *speaker = new I2S(OUTPUT, bclk, data);
  speaker->setBCLK(bclk);
  speaker->setDATA(data);
  speaker->setBitsPerSample(16);
  speaker->setBuffers(SPEAKER_BLOCKS, SPEAKER_BLOCK);
  if(!speaker->begin(SPEAKER_SAMPLE_RATE)) {
    delete(speaker);
    return false;
  }
  s_speaker = speaker;
  s_speaker->onTransmit(fillSpeaker);
  return true;
}

void PicoProtoShield::speakerTone(float hz){
  if(startSpeaker(getPin(INDEX_PIN_I2S_BCLK), getPin(INDEX_PIN_I2S_DATA)))
    playNote(hz, PLAY_FOREVER);
}

void PicoProtoShield::speakerTone(float hz, unsigned long ms){
  ms = min(ms, 0xFFFFFFFEUL / (SPEAKER_SAMPLE_RATE / 1000));
  if(startSpeaker(getPin(INDEX_PIN_I2S_BCLK), getPin(INDEX_PIN_I2S_DATA)))
    playNote(hz, ms * (SPEAKER_SAMPLE_RATE / 1000));
}

void PicoProtoShield::speakerStop(){
  playNote(NOTE_REST, 0);
}

bool PicoProtoShield::speakerIsPlaying(){
  return s_samplesLeft > 0;
}

void PicoProtoShield::speakerVolume(float percent){
  //Ears notice small changes in soft sounds much more than in loud ones. Squaring makes the steps feel even.
  float part = constrain(percent, 0, 100) / 100.0f;
  s_volume = SPEAKER_LOUDEST * part * part;
}
