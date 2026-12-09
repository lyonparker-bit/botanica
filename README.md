# Botanica

A spectral + granular plugin that lives inside an 8-bit greenhouse.

Signal chain: spectral pitch shift -> Color (emphasizes the bins that match your key) -> granular
(grain pitches also snap to your key) -> Saturate -> Crush -> Rain (reverb) -> Mix.

Everything is tied to the same Key + Scale, so the effects stay in tune with each other.

Build: see the GitHub Actions workflow, or `cmake -B build && cmake --build build --config Release`.
Spectral effects add about 46 ms of latency at 44.1 kHz (reported to your DAW).
