<!-- SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors -->
<!-- SPDX-License-Identifier: Apache-2.0 -->
# Tuning guide

For firmware and hardware engineers who tune the active noise cancellation (ANC) of an earphone for the first time. The four steps end with a set of ANC parameters to compile into the firmware. [中文](tuning-guide.zh.md)

> **How far this is proven**: the whole process has only been run with a simulated earphone, not with a real one. Numbers marked "rule of thumb" are common practice, not results of this tool. Trust your own measurements.

## 1. Can you use it?

All three have to be true:

- The chip has **no ANC of its own**, or you choose not to use it. A chip with its own ANC needs the format of its vendor, which this tool cannot export yet.
- The chip has a **low-latency path, sample by sample**: from a microphone sample to the anti-noise at the speaker in a few tens of microseconds. The usual path for calls works in frames of 10 ms; that is too slow for ANC.
- Each earphone has **two microphones**: an outer one (reference) that hears the noise outside, and an inner one (error) between the speaker and the ear canal that hears what is left.

## 2. What you need

| Equipment | What for | Without it |
|---|---|---|
| Ear simulator, or a head with artificial ears | The same conditions for every fitting, close to a real ear canal | In the hand or on a table all the bass leaks out; a design from that is useless |
| Loudspeaker connected to the computer | Plays the noise | The path of outside noise cannot be measured |
| Sound card for the microphone in the ear simulator | Measures the level at the eardrum | No transparency; noise cancellation is not affected |
| Sound calibrator (94 or 114 dB, 1 kHz) | Lets the plots show sound pressure levels | The design is the same without it |
| Quiet room | Added noise, quiet sweeps | Added noise is wrong, and sweeps have to be louder |
| Sample with debug firmware | Gives microphone data, takes parameters | No connection |
| Source of an impact sound, sound level meter | The 110 dB protection test in step 4 | That test stays open, so there is no production export |

Tune left and right separately: one project per earphone. Before production, measure several samples to make sure that differences between microphones and speakers do not make the ANC unstable.

## 3. What the firmware needs

Details are in [`firmware/README.md`](../../../../../firmware/README.md). As a checklist:

1. Build options: `OHACP_CFG_DEV_MODE=1`, `OHACP_CFG_NOISE_CONTROL=1`, `OHACP_CFG_ANC_ENGINE=1`, `OHACP_CFG_ANC_DEBUG=1`, and offline storage: measurements are stored in the earphone first.
2. In the low-latency path, call `ohacp_dev_anc_process(d, outer, inner, music)` for **every sample** and add the result to the speaker signal. Also while the ANC is off.
3. `anc_rate_hz` is the real sample rate of that path. It has to match the sample rate of the project.
4. Compile the `design_key.h` that the app makes into the debug firmware, as `cfg.anc_design_key`.
5. No automatic gain, noise reduction or high-pass on the two microphones. The gain is fixed, and the same when measuring and in normal use.
6. Never give debug firmware to customers. Before a release, check that `OHACP_CFG_ANC_DEBUG` and `OHACP_CFG_DEV_MODE` are 0.

## 4. The four steps

### Step 1: model and hardware

Enter the model, the side and the sample rate. Start with the default criteria: at least 15 dB mean reduction from 100 Hz to 1 kHz, at most 3 dB of boost, at most 2 dB(A) of added noise. Do not lower the margins; the least are 30 degrees and 6 dB.

### Step 2: measure

1. Put the earphone on the ear simulator, with the loudspeaker 0.5 to 1 m away (rule of thumb).
2. Start fitting 1. First the earphone plays sweeps, then the computer plays noise. Do not touch the earphone in between.
3. Take it off, put it on again, and measure the next one. Five in all, and **really put it on again** each time: people do not wear it the same way twice either.
4. Look at the curves. They should nearly cover each other. One that is clearly lower in the bass leaks.

**For transparency** the level at the eardrum is needed too:

1. Press "Sound card", choose the input of the ear simulator microphone, then press "Play noise": the loudspeaker should be heard and the level should move.
2. Take the earphone off, select "Open ear" and press "Measure the open ear". Once is enough.
3. From then on every fitting also records the ear simulator, which gives "Passive isolation".

After that **leave the gain of the sound card, the volume and the place of the loudspeaker as they are**. Transparency compares two recordings; after a change, repeat both.

**Measured with other software already?** Press "Import files"; no sample is needed. The secondary and the primary path need phase, and have to be measured in the noise cancellation path of the chip, with its processing delay.

You can keep one leaking fitting as the worst case: the ANC must not howl on somebody who wears the earphone loosely. If every fitting leaks, solve the tips and the housing first.

### Step 3: design

The app calculates a first version by itself. A good order from there:

1. **Feedforward first.** Start with 6 sections and 80 Hz to 2 kHz. Look at the predicted reduction, and at the boost in the treble.
2. **Then feedback.** It mostly adds reduction from 80 to 800 Hz, but amplifies a little above that; the app lets feedforward make up for it. The app takes the largest gain that the margins allow; you choose the band and the number of sections.
3. **With feedback, use music compensation**, or the feedback also cancels the bass of the music.
4. **Levels.** The first is the default. Feedforward makes wind louder, so keep a level with little of it for windy places.
5. Save a new version when you are content. Versions are kept, so you can always compare.

### Step 4: verify and export

1. **Measure the design** in five fittings. Put the earphone on again each time. The app loads the parameters and compares ANC off and on.
2. **Protection tests**, four of them: hand cupped over it, pulled halfway out, impact, outer microphone blocked. Listen for howling and distortion, and answer honestly.
3. When everything has passed, export for production and compile the header into the production firmware.
4. Listen again with that firmware: in silence, with music, in a call, walking and in wind. The app cannot test these.

## 5. What to change when a result is poor

### Measuring

| What you see | Likely cause | What to do |
|---|---|---|
| Low coherence, "noise too quiet" | Loudspeaker too quiet or room too loud | Turn it up; switch fans and air conditioning off |
| A microphone is overloaded | Loudspeaker or sweep too loud | Turn it down; if the analog gain is too high, change the firmware |
| Data is missing | Flash too slow, or the main loop polls too rarely | See "ANC debugging" in `firmware/README.md` |
| Bass differs a lot between fittings | Leaks | Other tip sizes; check the nozzle and the vents |
| The outside noise is not loud enough | Loudspeaker too quiet, or a low hum in the room | Turn it up, switch the air conditioning off; then repeat the open ear and passive isolation |
| An imported file: the phase runs backwards | That software uses the opposite sign of the phase | Invert the phase there and export again |
| A deep notch at the same frequency in every fitting | Acoustic resonance, or a blocked microphone port | Look at the housing. A filter cannot fill a deep notch |

### Designing

The app already limits the boost: it designs the feedback first, then lets the feedforward filter make up for what the feedback amplifies, and tries to stay within the "largest boost" of step 1. So look at two predicted numbers first: the **mean from 100 Hz to 1 kHz** and the **largest boost**.

| What you see | Likely cause | What to do |
|---|---|---|
| No usable filter found | Band too wide, or one fitting too bad | Make the feedback band narrower, then switch feedback off to see whether it is the reason |
| Little reduction | No feedback, few sections, or leaks | Use feedback; 6 feedforward sections; compare the fittings, the ones with a poor seal stand out |
| Boost above the criterion | The anti-noise arrives too late; the higher the frequency, the more it matters | Try other sections and bands and keep the best; if that is not enough, shorten the path in the firmware (higher sample rate, less buffering) |
| Boost just within the criterion | Prediction and measurement differ a little | Lower the criterion "largest boost" from 3 to 2 dB; the app designs for the new one |
| Feedback hardly does anything | Long delay from the speaker to the inner microphone, or one fitting limits the gain | See which fitting is the worst under "Stability"; shorten the path |

A large fit error is not always a problem: the example project has 23 % and still predicts 29 dB of reduction.

**What one change does**: predictions for fitting 1 of the example project, a synthetic earphone. They show the direction; your earphone will differ.

| Setting | Mean 100 Hz to 1 kHz | Largest boost |
|---|---|---|
| Feedforward 6 sections, 80 Hz to 2 kHz; feedback 4 sections, 80 to 800 Hz | −29.3 dB | +2.6 dB |
| Feedforward with 2 sections | −25.8 dB | +2.6 dB |
| Feedforward band 80 Hz to 1 kHz | −25.9 dB | +3.4 dB |
| Feedforward band 80 Hz to 4 kHz | −28.5 dB | +3.0 dB |
| No feedback | −18.7 dB | +3.8 dB |
| Gain margin 9 instead of 6 dB | −25.6 dB | +2.9 dB |
| Criterion for the boost 2 instead of 3 dB | −29.8 dB | +0.6 dB |

### Verifying

| What you see | Likely cause | What to do |
|---|---|---|
| Every fitting is much worse than predicted | The path in the firmware is not the one you measured, for example another gain, sample rate or microphone; or the loudspeaker was moved | After any change of firmware or housing, measure the paths again and design again |
| Only one fitting is much worse | Not seated well, or leaking | Put it on again and measure the next one; if it happens often, it is the seal |
| Too much boost | As "Boost above the criterion" | Lower the criterion "largest boost" by 1 dB and design again |
| Too much added noise | The filters amplify the noise of the microphones | Lower the gain limit outside the band; less feedback gain; microphones with less noise |
| Howls when covered by a hand | The inner microphone hears the speaker louder, and the feedback becomes unstable | Raise the gain margin from 6 to 9 dB and design again. It costs some reduction: 4 dB in the example project |
| The ANC switches itself off when walking or in wind | Very low frequencies are amplified, the speaker reaches its limit, and the protection acts | Lower the gain limit outside the band; raise the lower end of the feedforward band from 80 to 100 Hz |

Change one thing at a time, save a version, and measure. If you change several at once, you will not know which one helped.

## 6. Practise first

You can go through all four steps without an earphone. [`example/`](../example/) is a project of a **synthetic earphone**: its sound is calculated and stands for no real one. Five fittings are measured and one design is saved; one check and two protection tests are left for you.

Open the example project on the first page and press "Connect": the app connects to a simulated earphone. Putting it on, the noise and the hand over the earphone are simulated too; you only use the app. Try this:

1. In "Measure", find the fitting that leaks, and see how much less bass it has.
2. In "Design", change feedforward from 6 to 2 sections, and watch the fit error and the predicted reduction.
3. Set the upper end of the feedforward band to 1 kHz, then to 4 kHz, and watch reduction and boost.
4. Switch feedback off, and see how much reduction the bass loses. Compare with the table in section 5.
5. Save a new version, measure it in five fittings, do the protection tests, and export for production.

## 7. Words

| Word | Meaning |
|---|---|
| Feedforward | Calculates the anti-noise from what the outer microphone hears. Does most of the work |
| Feedback | Corrects what the inner microphone still hears. Effective, but howls when the gain is too high |
| Secondary path | From the speaker to the inner microphone |
| Primary path | From the noise outside to the inner microphone, relative to the outer one |
| Margin | How far away howling is. More is safer, and reduces less |
| Boost | What gets louder with the ANC on, often between 1 and 4 kHz |
| Sections | How many biquad filters. More follow the target better and cost more computation |
