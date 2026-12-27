#include "core/keyboard.hpp"
#include "core/keyboard_abi.hpp"

#include "ol/text.hpp"

namespace ol {

namespace {

/* What the game says about its keyboard. It is something else before the first use. */
enum class KeyboardState : int32_t { Open = 0, Confirmed = 1 };

/* How the game wants a text. */
class WideText {
  public:
    void set(const char *text) {
        int32_t length = 0;
        while (*text != '\0' && length < longestTyped) {
            uint32_t letter = next(text);
            if (letter >= 0x10000) {
                if (length + 2 > longestTyped) {
                    break; /* never leave half of a surrogate pair at the limit */
                }
                letter -= 0x10000;
                letters_[length++] = static_cast<char16_t>(0xD800U + (letter >> 10U));
                letters_[length++] = static_cast<char16_t>(0xDC00U + (letter & 0x3FFU));
            } else {
                letters_[length++] = static_cast<char16_t>(letter);
            }
        }
        letters_[length] = u'\0';
    }

    [[nodiscard]] const char16_t *letters() const { return letters_; }

  private:
    /* Takes one Unicode scalar off UTF-8. Malformed input becomes the replacement character;
     * valid continuation bytes already consumed belong to that replacement, and a non-continuation
     * stays for the next character. Bounds below also reject overlong forms and surrogate scalars. */
    static uint32_t next(const char *&text) {
        constexpr uint32_t replacement = 0xFFFD;
        const auto first = static_cast<uint8_t>(*text++);
        if (first < 0x80) {
            return first;
        }
        int32_t remaining = 0;
        uint32_t letter = 0;
        uint8_t least = 0x80;
        uint8_t most = 0xBF;
        if (first >= 0xC2 && first <= 0xDF) {
            remaining = 1;
            letter = first & 0x1FU;
        } else if (first >= 0xE0 && first <= 0xEF) {
            remaining = 2;
            letter = first & 0x0FU;
            least = first == 0xE0 ? 0xA0 : least;
            most = first == 0xED ? 0x9F : most;
        } else if (first >= 0xF0 && first <= 0xF4) {
            remaining = 3;
            letter = first & 0x07U;
            least = first == 0xF0 ? 0x90 : least;
            most = first == 0xF4 ? 0x8F : most;
        } else {
            return replacement;
        }
        for (int32_t i = 0; i < remaining; i++) {
            const auto byte = static_cast<uint8_t>(*text);
            if (byte < least || byte > most) {
                return replacement;
            }
            letter = (letter << 6U) | (byte & 0x3FU);
            text++;
            least = 0x80;
            most = 0xBF;
        }
        return letter;
    }

    char16_t letters_[longestTyped + 1];
};

using detail::KeyboardRequest;

/* The console reads these while the keyboard is open. */
WideText titleText;
WideText startText;
void (*whenDone)(const char *text); /* nullptr while the keyboard is closed */

KeyboardState state() {
    return static_cast<KeyboardState>(addresses::keyboardState.variable<int32_t>());
}

} // namespace

void resetKeyboard() {
    whenDone = nullptr;
}

bool isTyping() {
    return whenDone != nullptr;
}

bool typeText(const char *title, const char *start, void (*done)(const char *text)) {
    if (!done || isTyping() || !areKnown(needs<typingNeeds>) || state() == KeyboardState::Open ||
        addresses::systemScreen.variable<uint8_t>() != 0) {
        return false;
    }
    titleText.set(title);
    startText.set(start);
    const KeyboardRequest request = {.title = titleText.letters(), .start = startText.letters()};
    addresses::keyboardOpen.function<void(const KeyboardRequest *)>()(&request);
    if (state() != KeyboardState::Open) {
        return false;
    }
    whenDone = done;
    return true;
}

void updateKeyboard() {
    if (!isTyping() || state() == KeyboardState::Open || addresses::keyboardBusy.variable<uint8_t>() != 0) {
        return;
    }
    void (*const done)(const char *text) = whenDone;
    whenDone = nullptr;
    if (state() == KeyboardState::Confirmed) {
        constexpr int32_t mostBytes = 3; /* of a letter */
        char text[(longestTyped * mostBytes) + 1];
        TextWriter(text).append(reinterpret_cast<const char *>(addresses::keyboardText.get()));
        done(text);
    }
}

} // namespace ol
