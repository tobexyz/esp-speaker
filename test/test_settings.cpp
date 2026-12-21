#include "check.h"
#include "speaker_settings.h"

namespace {
sp::Json parse(const char* text) {
    sp::Json j;
    std::string err;
    bool ok = sp::Json::parse(text, strlen(text), j, &err);
    if (!ok) printf("  bad test json: %s\n", err.c_str());
    return j;
}
}  // namespace

TEST(settings_defaults) {
    spk::Settings s;
    CHECK(s.allowUnpaired);  // the first version has no pairing: any server may connect
    CHECK_STR(s.output, "headphone");
    CHECK_EQ(s.volume, 40);
    CHECK(!s.muted);
    CHECK_EQ(s.outputDelayMs, 0);
    CHECK(s.webPassword.empty());
}

TEST(settings_extra_gain_of_the_output_is_zero_to_nine_decibels_and_off_by_default) {
    spk::Settings s;
    CHECK_EQ(s.gainDb, 0);  // the default of the device is not changed
    std::string err;
    CHECK(s.apply(parse("{\"gainDb\":6}"), &err));
    CHECK_EQ(s.gainDb, 6);
    CHECK(s.apply(parse("{\"gainDb\":9}"), &err));
    CHECK(!s.apply(parse("{\"gainDb\":10}"), &err));
    CHECK(err.find("gainDb") != std::string::npos);
    CHECK(!s.apply(parse("{\"gainDb\":-1}"), &err));
    CHECK(!s.apply(parse("{\"gainDb\":\"loud\"}"), &err));
    CHECK_EQ(s.gainDb, 9);  // a wrong value changes nothing
    spk::Settings back;
    CHECK(back.apply(s.toJson(true), &err));
    CHECK_EQ(back.gainDb, 9);
}

TEST(settings_patch_changes_only_what_it_names) {
    spk::Settings s;
    std::string err;
    CHECK(s.apply(parse("{\"volume\":70,\"muted\":true}"), &err));
    CHECK_EQ(s.volume, 70);
    CHECK(s.muted);
    CHECK_STR(s.output, "headphone");
    CHECK(s.allowUnpaired);
}

TEST(settings_a_wrong_member_changes_nothing) {
    spk::Settings s;
    std::string err;
    CHECK(!s.apply(parse("{\"volume\":70,\"outputDelayMs\":9000}"), &err));
    CHECK_EQ(s.volume, 40);  // the valid member of the same patch is not applied either
    CHECK(err.find("outputDelayMs") != std::string::npos);
    CHECK(!s.apply(parse("{\"volume\":101}"), &err));
    CHECK(!s.apply(parse("{\"volume\":\"loud\"}"), &err));
    CHECK(!s.apply(parse("{\"muted\":1}"), &err));
    CHECK(!s.apply(parse("{\"output\":\"hdmi\"}"), &err));
    CHECK(!s.apply(parse("[1]"), &err));
    CHECK_EQ(s.volume, 40);
}

TEST(settings_outputs) {
    spk::Settings s;
    std::string err;
    for (const char* o : {"speaker", "headphone", "line"}) {
        std::string patch = std::string("{\"output\":\"") + o + "\"}";
        CHECK(s.apply(parse(patch.c_str()), &err));
        CHECK_STR(s.output, o);
    }
}

TEST(settings_device_name) {
    spk::Settings s;
    std::string err;
    CHECK(s.apply(parse("{\"deviceName\":\"Living room-2\"}"), &err));
    CHECK_STR(s.deviceName, "Living room-2");
    CHECK(!s.apply(parse("{\"deviceName\":\"\"}"), &err));
    CHECK(!s.apply(parse("{\"deviceName\":\"a<b>\"}"), &err));
    CHECK(!s.apply(parse("{\"deviceName\":\"123456789012345678901234567890123\"}"), &err));
    CHECK_STR(s.deviceName, "Living room-2");
}

TEST(settings_json_keeps_the_password_secret) {
    spk::Settings s;
    std::string err;
    CHECK(s.apply(parse("{\"webPassword\":\"secret\"}"), &err));
    sp::Json shown = s.toJson(false);
    CHECK(shown.get("webPassword") == nullptr);
    CHECK(shown.get("webPasswordSet") != nullptr && shown.get("webPasswordSet")->asBool());
    sp::Json stored = s.toJson(true);
    CHECK(stored.get("webPassword") != nullptr);
    // the stored form is read back to the same settings
    spk::Settings back;
    sp::Json parsed;
    std::string text = stored.dump();
    CHECK(sp::Json::parse(text, parsed));
    CHECK(back.apply(parsed, &err));
    CHECK_STR(back.webPassword, "secret");
    CHECK_STR(back.deviceName, s.deviceName);
    CHECK_EQ(back.volume, s.volume);
}

TEST(settings_password_removed_with_an_empty_text) {
    spk::Settings s;
    std::string err;
    CHECK(s.apply(parse("{\"webPassword\":\"secret\"}"), &err));
    CHECK(s.apply(parse("{\"webPassword\":\"\"}"), &err));
    CHECK(s.webPassword.empty());
    CHECK(s.apply(parse("{\"webPassword\":\"secret\"}"), &err));
    CHECK(s.apply(parse("{\"volume\":10}"), &err));  // a patch without the member keeps it
    CHECK_STR(s.webPassword, "secret");
}
