# 2.2.0
Release date:

- Updates:
  - Added modules:
    - Gmod (Gate delay, quantizer and duration modifier)
    - Mem (Addressed sample and hold)
    - Groover + expanders (Rhythm sequencer based on Barlow's indispensability theory)
    - Snap (Polyphonic time quantizer for gates)
    - Vary (Turing machine inspired, smooth and stepped polyphonic modulation)
    - Polytail (Each note takes its own tail so releases ring out; pitch and eight CV lanes travel
      with their notes)
    - Spreader (One input spread across up to sixteen channels between two bounds)
    - MFT + expanders (Two-way MIDI Fighter Twister mapping, per-gesture CV outputs and optional
      4×4 displays on your phone and over the patch)
  - The plugin license changed from BSD-3-Clause to GPL-3.0-or-later.
  - Connected expanders are visually seamless.
  - Save an Expandable together with its Expanders as the default to restore the entire chain when
    adding the module from the module browser.
  - Phi:
    - Phi now supports two driver modes (Clock and Phasor) and two hold modes (Sample and Hold and Track and Hold).
    - Phi and its connected expanders are now fully polyphonic.
    - Phi supports up to 64 steps where before it was capped at 16.
    - Phi now supports OutX.
    - Step gate (formerly Step trigger): renamed TRG to Gate; duration has a panel knob instead of
      a menu slider.
    - Menu "Reset mode": restart at once (default) or on the next Driver clock.
  - Spike:
    - Spike now supports two driver modes (Clock and Phasor) and two hold modes (Sample and Hold and Track and Hold).
    - Spike and its connected expanders are now fully polyphonic.
    - Gate duration can also be set in milliseconds instead of a fraction of the measured Driver
      period.
    - Gates can overlap across steps.
    - Spike supports up to 64 steps where before it was capped at 16.
    - ModX can now also randomize individual ratchet steps.
    - Menu "Reset mode": restart at once (default) or on the next Driver clock.
  - Via: has gained a trigger input. When connected operates as Sample and Hold, instead of Track and Hold.
  - Coerce and Coerce6: have gained a trigger input. When connected they operate in Sample and Hold mode, instead of Track and Hold.
  - ReX:
    - Start and Length have each gained two nudge ports, which move the start or change the length
      by one step.
  - ModX: Randomness can be set by knob, not only by polyphonic CV.
  - Arr:
    - Quantize mode moved from context menu to panel. "Snap to quantized values" stays in the context menu.
    - Octave and Steps have been removed (old patches saved in Octave or Steps load as Fraction mode
      with the matching values).
    - Fractions can now be specified as volts or a fraction of the selected voltage range.
    - Eight new scales: minor and major pentatonic, blues minor, Dorian, Mixolydian, harmonic minor,
      Phrygian and Lydian.
    - Note entry accepts every enharmonic spelling (E#, Fb, B#, Cb) and the ♯ and ♭ signs.
    - Voltage range and unipolar/bipolar settings moved from context menu to panel switches, with a new 2 V range.
  - Bank:
    - Voltage range moved from context menu to panel switches, with a new 2 V range and a bipolar option.
- Changes:
  - The segment display used by Arr, Bank, Spike and Phi now correctly shows the active steps,
    even when the segment is split into several pieces.
  - Left side expanders are applied from left to right; 2.1.2 applied them from right to left.
    If you mixed left side expanders, your patch might sound different and you will have to reverse the order.
  - Click a module's top-corner connection lights to add compatible expanders from native menus.
  - One theme for all SIM modules: Vapor, Dark or Light. It no longer follows Rack's "Prefer dark
    panels" setting.
  - InX next to Spike or Bank now uses Rack's Schmitt trigger standard.
  - Phi and Spike: "Remember speed after reset" is always on and the menu option is gone. A reset
    keeps the measured clock period, so the first steps after it keep their gate, ratchet and glide timing.
  - Phi and Spike: When clock-driven, GaitX's Step Phase waits for the second clock pulse, when
    the clock period is known, and stays at 0 V until then.
  - Spike: Duration CV adds to or subtracts from the Duration knob (±5 V = full range) instead of
    scaling it; Duration defaults to 50%.
  - ModX: Glide CV now scales the knob glide time instead of switching glide on.
  - Tie: Glide time range up to 1 s instead of 0.3 s.
  - Arr: With Snap on, Arr always outputs scale notes; knobs left off-scale by an earlier root or
    scale change now play the nearest note.
- Fixed:
  - Phi:
    - Next triggers are ignored for 1 ms after a reset, as Clock triggers already were.
    - Shortening the sequence no longer draws a new random step.
    - Glide starts from the last output voltage and behaves the same in reverse.
  - Spike: OutX in Individual Cut mode would cut gates that had no connected output.
  - Arr: With coarse quantization, snapping knobs move a whole step instead of getting stuck.
  - Tie:
    - Glide holds the played pitch and finishes cleanly.
    - The Active output falls when a glide ends.
    - Each polyphonic voice has its own gate delay; voices no longer affect each other.
  - Coerce and Coerce6: Octave Fold picks the nearest octave. An input of 0.9 V with a selection at
    0 V now gives 1 V instead of 0 V.
  - Coerce6: Unplugging an input clears its own output.
  - Switches on light panels glow in their own color instead of white.

# 2.1.2
- Updates:
    - Arr: The snapping of knobs to quantized values is now optional. This prevents odd behavior when the quantize steps are relatively large compared to the knob's range.
- Fixed:
  - Out<sup>x</sup> zero voltage output for connected ports beyond the end of the data buffer.
  - Via zero voltage output when no channels left after Out<sup>x</sup> cut.
  - Phi would only generate an output when poly in was connected. Even when In<sup>x</sup> was connected using insert mode.
  - Add Expander menu option for Bank caused a crash.
  - Out<sup>x</sup> in normalled mode would always output 1V. So In<sup>x</sup> in Add mode, or selected voltage range had no effect.

# 2.1.1 
Release date: May 11, 2024

- Changes:
  - Spike and Phi have an option to respond to negative NEXT triggers for reverse direction
  - Minor graphical improvements
  - Out<sup>x</sup> now defaults to normalled
- Fixed:
  - The parameter cache invalidation of expanders was broken in the published release. This fix results in a significantly lower CPU usage for expanded expandables.
  - [issue #5](https://github.com/imDanSable/SIM/issues/5) Out<sup>x</sup> would output data beyond the end of a shortened data buffer.
  - [issue #4](https://github.com/imDanSable/SIM/issues/4) Segment of Arr<sup>x</sup> now only reflects shortening from input adapters and not from output adapters for clarity.

# 2.1.0
release date: April 12, 2024

- Updates:
    - Added modules:
      - Phi I(Sequencer)
      - Spike (Gate Sequencer)
      - Re<sup>x</sup> (Expander)
      - In<sup>x</sup> (Expander)
      - Out<sup>x</sup> (Expander)
      - Via (Expandable)
      - Bank (Value provider)
      - Arr (Value provider)
      - Tie (Legato)

# 2.0.1

Release date: February 7, 2024

- Fixed: 
    - When input 'quant' is not connected, the output will be equal to the input instead of zeros.

# 2.0.0

Release date: March 10, 2024

Initial release.
