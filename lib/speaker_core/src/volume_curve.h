// The volume of the speaker (0 to 100 percent) as the analog volume of the DAC: a register from 0 (the lowest, -78.3 dB) to 127 (0 dB) of the headphone and the
// speaker drivers of the TLV320DAC3101. The curve is linear in decibels from -45 dB (1 percent) to 0 dB (100 percent); 0 percent is the lowest step.
#pragma once

namespace spk {

/// The gain in decibels of a volume in percent (0 or less: -78.3, the lowest step of the DAC).
double volumeDecibels(int percent);

/// The register value (0 to 127) of a volume in percent. 0 percent gives 0.
int volumeRegister(int percent);

}  // namespace spk
