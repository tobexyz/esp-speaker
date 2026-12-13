#include "volume_curve.h"

#include <cmath>

namespace spk {

double volumeDecibels(int percent) {
    if (percent <= 0) return -78.3;
    if (percent > 100) percent = 100;
    return -45.0 * (1.0 - (double)percent / 100.0);
}

int volumeRegister(int percent) {
    if (percent <= 0) return 0;
    double db = volumeDecibels(percent);
    int reg = (int)std::lround(127.0 + db / 0.617);  // 127 steps cover 78.3 dB
    return reg < 1 ? 1 : reg > 127 ? 127 : reg;
}

}  // namespace spk
