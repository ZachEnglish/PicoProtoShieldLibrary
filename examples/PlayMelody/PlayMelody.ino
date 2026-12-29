/*  PlayMelody.ino

    Purpose:
      Learn how to keep a list of things in an array, and how to use a loop to go
      through it.

    What it does:
      Push the rotary knob to play "Ode to Joy" by Beethoven. Pot 1 sets the
      speed, even while it is playing. The OLED shows the name of each note.

    TODOs (Things that are broken/not yet working/could be improved):
      None

    Special Notes:
      To play your own song, change the MELODY list. Each line is one note and how
      many beats it lasts. NOTE_REST is a silence.
*/

#include "PicoProtoShield.h"

PicoProtoShield g_pps;

//One note of a song
struct Note {
  int pitch;        //in Hz
  float beats;      //how long it lasts
  const char *name; //what to show on the screen
};

const Note MELODY[] = {
  {NOTE_E4, 1, "E"}, {NOTE_E4, 1, "E"}, {NOTE_F4, 1, "F"}, {NOTE_G4, 1, "G"},
  {NOTE_G4, 1, "G"}, {NOTE_F4, 1, "F"}, {NOTE_E4, 1, "E"}, {NOTE_D4, 1, "D"},
  {NOTE_C4, 1, "C"}, {NOTE_C4, 1, "C"}, {NOTE_D4, 1, "D"}, {NOTE_E4, 1, "E"},
  {NOTE_E4, 1.5, "E"}, {NOTE_D4, 0.5, "D"}, {NOTE_D4, 2, "D"},

  {NOTE_E4, 1, "E"}, {NOTE_E4, 1, "E"}, {NOTE_F4, 1, "F"}, {NOTE_G4, 1, "G"},
  {NOTE_G4, 1, "G"}, {NOTE_F4, 1, "F"}, {NOTE_E4, 1, "E"}, {NOTE_D4, 1, "D"},
  {NOTE_C4, 1, "C"}, {NOTE_C4, 1, "C"}, {NOTE_D4, 1, "D"}, {NOTE_E4, 1, "E"},
  {NOTE_D4, 1.5, "D"}, {NOTE_C4, 0.5, "C"}, {NOTE_C4, 2, "C"}
};
const int MELODY_LENGTH = sizeof(MELODY) / sizeof(MELODY[0]); //the computer counts the notes for us

void setup() {
  g_pps.begin();
  showText("Push knob");
}

void loop() {
  if (g_pps.buttonRotaryPressed()) {
    for (int i = 0; i < MELODY_LENGTH; i++)
      playNote(MELODY[i]);
    showText("Push knob");
  }
}

void playNote(Note note) {
  float beatsPerMinute = 60 + g_pps.pot1Read() * 180 / BOARD_VOLTAGE; //60 is slow and 240 is fast
  int milliseconds = note.beats * 60000 / beatsPerMinute;

  //Stop a little early. Without a gap, two of the same note would sound like one long one.
  int gap = milliseconds / 10;
  g_pps.speakerTone(note.pitch, milliseconds - gap);
  showText(note.name); //the speaker keeps playing while this happens
  while (g_pps.speakerIsPlaying())
    ; //wait for the end of the note
  delay(gap);
}

void showText(const char text[]) {
  g_pps.oledClear();
  g_pps.oledSetTextSize(2);
  g_pps.oledPrint(text);
  g_pps.oledDisplay();
}
