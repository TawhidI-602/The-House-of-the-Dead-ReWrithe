// the files check's sentences with their file names and numbers (game/files_check.cpp) are found in every language
#include "check.h"

#include "game/lang.h"

#include <filesystem>
#include <string>

using namespace hotd;

TEST(setuphints, composed_sentences_translated)
{
    lang::setDataDirs({test::sourceDir()});
    // {sentence, what of it must stay in the translation}
    const std::pair<const char*, const char*> said[] = {
        {"That file is not a zip (or it is damaged): choose the arcade ROMs as a .zip or a folder.", ".zip"},
        {"These look like ROMs of another game (or another revision): The House of the Dead needs MAME's hotd set (Revision A).", "MAME"},
        {"A .7z archive is not read: unpack it (or repack it as a .zip) and choose that.", ".7z"},
        {"This zip holds another archive (inner-42.zip): unpack the outer one and choose the inner zip.", "inner-42.zip"},
        {"'D:\\games\\hotd99' not found. Choose the folder (or the .zip) of your installed PC version (1998).", "D:\\games\\hotd99"},
        {"cannot read the zip: bad header 77", "bad header 77"},
        {"BIGGER.VMC: a different version of the file, accepted; an unpatched 1998 copy is recommended.", "BIGGER.VMC"},
        {"37 sound file(s) missing: those sounds stay silent.", "37"},
        {"Your settings and scores cannot be saved (read-only folder or full disk). See hotd.log.", "hotd.log"},
    };
    int languages = 0;
    for (const auto& l : lang::available()) {
        if (l.code == "en") continue;
        std::string err;
        CHECK_MSG(lang::set(l.code, &err), l.code + ": " + err);
        ++languages;
        for (const auto& [english, keep] : said) {
            const std::string t = lang::tr(english);
            CHECK_MSG(t != english, l.code + ": English: " + english);
            CHECK_MSG(t.find(keep) != std::string::npos && t.find('{') == std::string::npos, l.code + ": " + t);
        }
    }
    lang::set("en");
    CHECK(languages >= 32);
}
