#include <algorithm>
#include <fstream>
#include <sstream>

#include "check.h"
#include "speaker_page.h"

namespace {

std::string readFile(const char* name) {
    std::ifstream in(std::string(FIXTURE_DIR) + "/" + name, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

std::vector<std::string> linesOf(const std::string& text) {
    std::vector<std::string> lines;
    std::stringstream ss(text);
    std::string line;
    while (std::getline(ss, line)) lines.push_back(line);
    return lines;
}

// The page as it was before the Pairing card existed: the comparisons below are about the split into parts, not about the card.
// What the speaker has added to its Audio tab since that page: the extra gain (a row, a line of text and a member of the list F of the script).
std::string withoutGain(std::string page) {
    const std::string row =
        "  <div class=\"row\"><label for=\"gainDb\">Extra gain (dB)</label><input id=\"gainDb\" type=\"range\" min=\"0\" max=\"9\"><output></output></div>\n";
    size_t at = page.find(row);
    if (at != std::string::npos) {
        size_t end = page.find("</small>\n", at + row.size());
        page.erase(at, end + 9 - at);
    }
    // the kit shows the reason of a failed firmware update since: the same line as before, with the reason
    const std::string newer =
        "const d=await r.json().catch(()=>({}));msg('mmsg',r.ok?'Updated. Restarting…':'The update failed'+(d.error?': '+d.error:''),r.ok?'ok':'err');if(r.ok)setTimeout(()=>location.reload(),8000)}"
        "catch(e){msg('mmsg','The update failed: the device did not answer (the connection broke while the file was sent)','err')}};";
    const std::string older =
        "msg('mmsg',r.ok?'Updated. Restarting…':'The update failed',r.ok?'ok':'err');if(r.ok)setTimeout(()=>location.reload(),8000)}catch(e){msg('mmsg','The update failed','err')}};";
    size_t u = page.find(newer);
    if (u != std::string::npos) page.replace(u, newer.size(), older);
    size_t f = page.find("'muted','gainDb',");
    if (f != std::string::npos) page.erase(f + 8, 9);
    return page;
}

kit::PageParts withoutPairing() {
    kit::PageParts parts = kSpeakerPage;
    parts.systemCards = nullptr;
    parts.extraScript = nullptr;
    return parts;
}

}  // namespace

// The page of the speaker before it was split into the shared parts (esp-device-kit) and its own: the fixture is that page as it was.
TEST(page_is_the_old_page_put_together_from_the_parts) {
    std::string before = readFile("index_before_device_kit.html");
    std::string after = withoutGain(kit::assemblePage(withoutPairing()));
    CHECK(before.size() > 10000);

    // everything before and after the script is the same, byte for byte
    size_t b = before.find("<script>\n"), a = after.find("<script>\n");
    CHECK(b != std::string::npos && a == b);
    CHECK_EQ(after.substr(0, a), before.substr(0, b));
    size_t be = before.find("</script></body></html>"), ae = after.find("</script></body></html>");
    CHECK_EQ(after.substr(ae), before.substr(be));
    CHECK(ae - a > 5000);  // the script is there
}

// The script is the same statements in a different order (the common ones first): the same lines, except for the one line that was split in two
// (the helper $ is common, the variables of the page are the speaker's).
TEST(script_has_every_line_of_the_old_script) {
    std::string before = readFile("index_before_device_kit.html");
    std::string after = withoutGain(kit::assemblePage(withoutPairing()));
    // the one change to a line of the old script since the split: the status table says whether the session is paired (or waits for the pairing window)
    const std::string added =
        "['Session',l.awaitingGesture?'a server wants to pair: hold the BOOT button for 2 s':l.codeAttempt?'pairing with the code…':l.paired?'paired (long-term key)':'unpaired'],";
    size_t at = after.find(added);
    CHECK(at != std::string::npos);
    if (at != std::string::npos) after.erase(at, added.size());
    std::vector<std::string> oldLines = linesOf(before), newLines = linesOf(after);

    const std::string common = "const $=id=>document.getElementById(id);";
    const std::string own = "let S={},timer=null,pend={};";
    auto take = [](std::vector<std::string>& v, const std::string& line) {
        auto it = std::find(v.begin(), v.end(), line);
        bool found = it != v.end();
        if (found) v.erase(it);
        return found;
    };
    CHECK(take(newLines, common));
    CHECK(take(newLines, own));
    newLines.push_back(common + own);

    CHECK_EQ(oldLines.size(), newLines.size());
    std::sort(oldLines.begin(), oldLines.end());
    std::sort(newLines.begin(), newLines.end());
    CHECK(oldLines == newLines);
    CHECK_EQ(after.size(), before.size() + 1);  // the one more line break of the split line
}

TEST(the_common_script_comes_first) {
    std::string after = withoutGain(kit::assemblePage(withoutPairing()));
    size_t common = after.find("const $=id=>document.getElementById(id);\n");
    size_t jget = after.find("async function jget(");
    size_t own = after.find("let S={},timer=null,pend={};\n");
    size_t fill = after.find("function fill(s)");
    CHECK(common != std::string::npos && common < jget);
    CHECK(jget < own && own < fill);  // what the speaker's script uses is defined by then (function declarations are hoisted anyway)
}

// The page the device serves has the Pairing card of the kit.
TEST(the_speaker_page_has_the_pairing_card) {
    std::string page = kit::assemblePage(kSpeakerPage);
    CHECK(page.find("id=\"pairCard\"") != std::string::npos);
    CHECK(page.find("async function loadPairing") != std::string::npos);
    CHECK(page.find("Allow any server") != std::string::npos);  // the unpaired switch is still the speaker's own setting
}
