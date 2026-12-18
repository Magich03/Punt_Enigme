// For example's sake, let's assume this effect will be a constant, low-level buzz that will slowly fade in.
// We want the effect to last for the full 30 samples, but we want to spend the first 5 samples (that's the first 0.5 seconds of the effect) slowly fading in.

// Let's start by creating our CWaveGenParams.
// Note that the only variables we set here are MaxAmplitude and RumbleChannel because they are the only two values that GenerateFlatEffect care about.
local params = CWaveGenParams();
params.SetRumbleChannel(RumbleChannel_Left());
params.SetMaxAmplitude(1.0);

// Create a new instance of CRumbleWaveform
local waveform = CRumbleWaveform();
// Generate a simple flat waveform:
waveform.GenerateFlatEffect(params);
// Now, make it fade in slowly for the first 5 samples (0.5 seconds).
waveform.EaseInWaveform(5, RumbleChannel_Left());
// Finally, make all channels copy the left channel's waveform:
waveform.CopyToAllChannels(RumbleChannel_Left());