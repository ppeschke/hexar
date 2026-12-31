#pragma once

namespace client
{

// All the sounds are made in audio.cpp; there are no sound files.
// Without a working sound device the game just runs silently, and all of these do nothing.
void OpenAudio();
void CloseAudio();

// The background: soft chords that slowly change, and a quiet, random blip every now and then. Call it every frame.
void RunAudio(float seconds);

void PlayHover();		// the pointer has entered a tile
void PlayPurchase();	// someone has bought a tile or a piece
void PlayDestroyed();	// a piece has been shot or beaten

// The volume, as a percentage, goes for everything. It's kept in HexarSound.txt, in the folder the game was started in.
int Volume();
bool Muted();
void ToggleMute();
void ChangeVolume(int percent);	// up or down by this much; turning it up also unmutes
}
