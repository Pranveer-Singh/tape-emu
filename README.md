# Tape Emu

A tape emulation effect for Windows (VST3). It adds the warmth, pitch wobble and hiss of an old tape machine. It works in FL Studio, which I use to make music.

I built this as a learning project in C++ with the JUCE framework. Claude helped write the code, and I made my own changes and tested it in FL Studio.

## Controls

| Control | What it does |
| --- | --- |
| Drive | Pushes the signal into soft saturation, 0 to 24 dB |
| Wow | Slow pitch drift, like an uneven tape motor |
| Flutter | Faster pitch wobble |
| Tone | Rolls off the high end, from 2 to 20 kHz |
| Noise | Adds tape hiss |
| Mix | Blends the original and processed sound |
| Output | Final volume, -12 to +12 dB |

## How it works

The sound goes through a short delay whose length keeps changing, which creates the wow and flutter. It is then saturated, given a small low-end boost around 70 Hz, filtered and mixed with hiss. The left and right channels drift separately, which adds a little stereo movement.

The plugin reports its 4 ms delay to the music software, so the original and processed sound stay lined up.

The audio code is in Source/TapeDSP.h and does not depend on JUCE. GitHub Actions builds the Windows plugin after every change.

## Install

Sign in to GitHub, open the latest successful run under the Actions tab, and download TapeEmu-VST3-Windows. Unzip it and copy the Tape Emu.vst3 folder into C:\Program Files\Common Files\VST3. In FL Studio, open Options, then Manage plugins, then Find installed plugins.

## Known limits

It is stereo only and uses JUCE's basic control panel. Knob changes are smoothed over 20 ms (50 ms for Wow and Flutter), except Tone, so a very fast Tone sweep may still click. High Drive settings can add some digital harshness, because there is no oversampling yet.
