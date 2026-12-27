#include "check.hpp"
#include "fake_keyboard.hpp"
#include "game.hpp"
#include "menu.hpp"

#include "ol/keyboard.hpp"

using namespace ol;
using fake::Keyboard;

namespace {

std::string typed;

void keep(const char *text) {
    typed = text;
}

} // namespace

TEST(typesAText) {
    test::start();
    Keyboard::use();
    typed.clear();
    CHECK(typeText("Name", "Caf\u00e9 \u20ac", keep));
    CHECK(isTyping());
    CHECK(!typeText("Name", "", keep));
    CHECK(Keyboard::title == u"Name");
    CHECK(Keyboard::start == u"Caf\u00e9 \u20ac");
    test::frames(3);
    CHECK_EQUAL(typed, "");
    Keyboard::confirm("Bar");
    CHECK_EQUAL(typed, "Bar");
    CHECK(!isTyping());
}

TEST(aCancelledTextIsNotUsed) {
    test::start();
    Keyboard::use();
    typed.clear();
    CHECK(typeText("Name", "", keep));
    Keyboard::cancel();
    CHECK(!isTyping());
    CHECK_EQUAL(typed, "");
}

TEST(theKeyboardStaysAwayFromOtherScreens) {
    test::start();
    CHECK(!typeText("Name", "", keep));
    Keyboard::use();
    Keyboard::showSystemScreen(true);
    CHECK(!typeText("Name", "", keep));
    Keyboard::showSystemScreen(false);
    CHECK(typeText("Name", "", keep));
}

TEST(aNumberOfTheMenuCanBeTyped) {
    test::start();
    test::openMenu();
    CHECK(test::choose("Inner"));
    CHECK(test::select("Speed"));
    test::press(buttons::cross); /* no keyboard in this version of the game */
    CHECK_EQUAL(test::speed, 3);
    CHECK(!test::shows(">Type<"));

    Keyboard::use();
    test::frame();
    CHECK(test::shows(">Type<"));
    test::press(buttons::cross);
    CHECK_EQUAL(Keyboard::opened, 1);
    CHECK(Keyboard::title == u"Speed");
    CHECK(Keyboard::start == u"3");
    Keyboard::confirm("8");
    CHECK_EQUAL(test::speed, 8);
    CHECK(test::shows(">8x<"));

    test::press(buttons::cross);
    Keyboard::confirm("fast");
    CHECK_EQUAL(test::speed, 8);
    CHECK(test::shows("not a number"));

    test::press(buttons::cross);
    Keyboard::cancel();
    CHECK_EQUAL(test::speed, 8);
    test::press(test::openCombo);
    CHECK(test::game.saved.find("speed=8\n") != std::string::npos);
}

TEST(typesNonBmpCharactersAsUtf16SurrogatePairs) {
    test::start();
    Keyboard::use();
    CHECK(typeText("Name \U0001F600", "Caf\u00e9 \U0001F600 \U0001F680", keep));
    CHECK(Keyboard::title == u"Name \U0001F600");
    CHECK(Keyboard::start == u"Caf\u00e9 \U0001F600 \U0001F680");
    Keyboard::cancel();
}

TEST(aSurrogatePairFitsExactlyAtTheKeyboardLimit) {
    test::start();
    Keyboard::use();
    const std::string start = std::string(longestTyped - 2, 'x') + "\U0001F600" + "not shown";
    const std::u16string wanted = std::u16string(longestTyped - 2, u'x') + u"\U0001F600";
    CHECK(typeText("Name", start.c_str(), keep));
    CHECK(Keyboard::start == wanted);
    CHECK_EQUAL(Keyboard::start.size(), static_cast<size_t>(longestTyped));
    Keyboard::cancel();
}

TEST(aSurrogatePairIsNotSplitWhenOnlyOneCodeUnitRemains) {
    test::start();
    Keyboard::use();
    const std::string start = std::string(longestTyped - 1, 'x') + "\U0001F600" + "z";
    CHECK(typeText("Name", start.c_str(), keep));
    CHECK(Keyboard::start == std::u16string(longestTyped - 1, u'x'));
    Keyboard::cancel();
}

TEST(nonBmpTextIsBoundedByUtf16CodeUnits) {
    test::start();
    Keyboard::use();
    std::string start;
    std::u16string wanted;
    for (int32_t i = 0; i < longestTyped / 2; i++) {
        start += "\U0001F600";
        wanted += u"\U0001F600";
    }
    start += "\U0001F600";
    CHECK(typeText(start.c_str(), start.c_str(), keep));
    CHECK(Keyboard::title == wanted);
    CHECK(Keyboard::start == wanted);
    CHECK_EQUAL(Keyboard::start.size(), static_cast<size_t>(longestTyped));
    Keyboard::cancel();
}

TEST(theKeyboardAcceptsUnicodeScalarBoundaries) {
    test::start();
    Keyboard::use();
    constexpr const char *start = "\xC2\x80\xDF\xBF\xE0\xA0\x80\xED\x9F\xBF\xEE\x80\x80"
                                  "\xEF\xBF\xBF\xF0\x90\x80\x80\xF4\x8F\xBF\xBF";
    const std::u16string wanted = {0x0080, 0x07FF, 0x0800, 0xD7FF, 0xE000, 0xFFFF, 0xD800, 0xDC00, 0xDBFF, 0xDFFF};
    CHECK(typeText("Name", start, keep));
    CHECK(Keyboard::start == wanted);
    Keyboard::cancel();
}

TEST(malformedUtf8BecomesReplacementCharactersWithoutLosingFollowingText) {
    struct Example {
        const char *text;
        std::u16string wanted;
    };
    const Example examples[] = {
        {"A\x80"
         "B",
         u"A\uFFFD"
         "B"},
        {"\xC0\xAF", u"\uFFFD\uFFFD"}, /* an overlong slash */
        {"\xE0\x80\xAF", u"\uFFFD\uFFFD\uFFFD"},
        {"\xED\xA0\x80", u"\uFFFD\uFFFD\uFFFD"}, /* an encoded surrogate */
        {"\xF0\x80\x80\xAF", u"\uFFFD\uFFFD\uFFFD\uFFFD"},
        {"\xF4\x90\x80\x80", u"\uFFFD\uFFFD\uFFFD\uFFFD"}, /* above U+10FFFF */
        {"\xE2\x82", u"\uFFFD"},
        {"\xF0\x9F\x98", u"\uFFFD"},
        {"\xE2"
         "A\xA1",
         u"\uFFFD"
         "A\uFFFD"},
        {"\xF5"
         "Z",
         u"\uFFFD"
         "Z"},
    };
    for (const Example &example : examples) {
        test::start();
        Keyboard::use();
        CHECK(typeText("Name", example.text, keep));
        CHECK(Keyboard::start == example.wanted);
        Keyboard::cancel();
    }
}
