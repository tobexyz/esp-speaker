// The board YB-ESP32-S3-DAC (https://github.com/yellobyte/YB-ESP32-S3-DAC): ESP32-S3 with a TLV320DAC3101 stereo DAC, a stereo class-D speaker amplifier and a
// 3.5 mm headphone jack. The DAC is on I2C (address 0x18, SDA GPIO8, SCL GPIO9, reset GPIO21) and gets its clock from the bit clock of the I2S bus (no MCLK needed).
#include <Arduino.h>
#include <TLV320DAC3101.h>
#include <Wire.h>

#include "board.h"
#include "volume_curve.h"

namespace board {

Output outputFromName(const char* name) {
    if (name != nullptr && strcmp(name, "headphone") == 0) return Output::Headphone;
    if (name != nullptr && strcmp(name, "line") == 0) return Output::Line;
    return Output::Speaker;
}

namespace {

class YbEsp32S3Dac : public Board {
public:
    const char* name() const override { return "YB-ESP32-S3-DAC (TLV320DAC3101)"; }
    I2sPins pins() const override { return {5, 6, 7, -1}; }
    int ledPin() const override { return 47; }
    int buttonPin() const override { return 0; }

    bool init(int sampleRate) override {
        ready_ = false;
        // The reset pin of the DAC is wired to GPIO21 (solder bridge TLV_RESET, closed by default) and holds the chip in reset until it is released: without this
        // the DAC does not answer on I2C ("Failed to initialize I2C interface").
        pinMode(kReset, OUTPUT);
        digitalWrite(kReset, LOW);
        delay(10);
        digitalWrite(kReset, HIGH);
        delay(20);
        Wire.begin(kSda, kScl);
        Wire.beginTransmission(kAddress);
        if (Wire.endTransmission() != 0) {
            error_ = "the DAC does not answer on I2C (address 0x18, SDA GPIO8, SCL GPIO9, reset GPIO21: is the solder bridge TLV_RESET closed?)";
            return false;
        }
        tlv320_init_config_t cfg;
        cfg.sample_frequency = (float)sampleRate;
        cfg.i2s_format = TLV320DAC3100_FORMAT_I2S;
        cfg.i2s_data_len = TLV320DAC3100_DATA_LEN_16;
        cfg.pll_clk_input = TLV320DAC3100_PLL_CLKIN_BCLK;
        cfg.codec_clk_input = TLV320DAC3100_CODEC_CLKIN_PLL;
        cfg.dac_gain_left = 0.0f;  // the volume is the analog volume of the output drivers
        cfg.dac_gain_right = 0.0f;
        cfg.dac_gain_ctrl = TLV320_VOL_INDEPENDENT;
        if (!dac_.initDAC(&cfg)) {
            error_ = dac_.getLastError();
            if (error_.length() == 0) error_ = "the DAC does not answer";
            return false;
        }
        ready_ = true;
        apply();
        return true;
    }

    bool ready() const override { return ready_; }

    void setOutput(Output output) override {
        output_ = output;
        apply();
    }
    void setVolume(int percent) override {
        volume_ = percent;
        if (ready_) applyVolume();
    }
    void setMuted(bool muted) override {
        muted_ = muted;
        if (ready_) dac_.setDACVolumeControl(muted_, muted_, TLV320_VOL_INDEPENDENT);
    }
    const char* lastError() const override { return error_.c_str(); }

    String diagnostics() override {
        if (!ready_) return String();
        // page, register: 0/0x04 clock mux, 0x05 PLL, 0x0B NDAC, 0x0C MDAC, 0x25 and 0x26 status of DAC and drivers, 0x3F data path, 0x40 to 0x42 DAC volume;
        // 1/0x1F headphone drivers, 0x20 speaker amplifier, 0x23 routing, 0x24 and 0x25 headphone gain, 0x26 speaker gain, 0x2A speaker driver
        static const uint8_t regs[][2] = {{0, 0x04}, {0, 0x05}, {0, 0x0B}, {0, 0x0C}, {0, 0x25}, {0, 0x26}, {0, 0x3F}, {0, 0x40}, {0, 0x41}, {0, 0x42},
                                          {1, 0x1F}, {1, 0x20}, {1, 0x23}, {1, 0x24}, {1, 0x25}, {1, 0x26}, {1, 0x2A}};
        String out;
        char buf[16];
        for (const auto& r : regs) {
            uint8_t v = 0;
            if (dac_.getRegisterValue(r[0], r[1], &v)) snprintf(buf, sizeof(buf), "%u/%02X=%02X ", r[0], r[1], v);
            else snprintf(buf, sizeof(buf), "%u/%02X=?? ", r[0], r[1]);
            out += buf;
        }
        return out;
    }

private:
    static const int kSda = 8;
    static const int kScl = 9;
    static const int kReset = 21;
    static const uint8_t kAddress = 0x18;

    void applyVolume() {
        uint8_t reg = (uint8_t)spk::volumeRegister(volume_);
        if (output_ == Output::Speaker) dac_.setSpeakerVolume(reg);
        else dac_.setHeadphoneVolume(reg);
    }

    void apply() {
        if (!ready_) return;
        // one of the two drivers at a time: the jack (headphone or line level) or the loudspeaker amplifier
        uint8_t reg = (uint8_t)spk::volumeRegister(volume_);
        if (output_ == Output::Speaker) {
            dac_.configHeadphoneOutput(false, false, 0);
            dac_.configSpeakerOutput(true, reg);
        } else {
            dac_.configSpeakerOutput(false, 0);
            dac_.configHeadphoneOutput(true, output_ == Output::Line, reg);
        }
        dac_.setDACVolumeControl(muted_, muted_, TLV320_VOL_INDEPENDENT);
    }

    TLV320DAC3101 dac_;
    bool ready_ = false;
    Output output_ = Output::Headphone;
    int volume_ = 40;
    bool muted_ = false;
    String error_;
};

YbEsp32S3Dac gBoard;

}  // namespace

Board& current() { return gBoard; }

}  // namespace board
