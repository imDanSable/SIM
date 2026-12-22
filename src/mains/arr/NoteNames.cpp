#include "NoteNames.hpp"

#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <string>
#include <string_view>

namespace arr {
namespace {

constexpr std::string_view kSharpNoteNames[12] = {
    "C", "C♯", "D", "D♯", "E", "F", "F♯", "G", "G♯", "A", "A♯", "B",
};
constexpr std::string_view kFlatNoteNames[12] = {
    "C", "D♭", "D", "E♭", "E", "F", "G♭", "G", "A♭", "A", "B♭", "B",
};

constexpr std::string_view kSharp = "♯";
constexpr std::string_view kFlat = "♭";

int baseSemitone(char note)
{
    switch (note) {
        case 'C': return 0;
        case 'D': return 2;
        case 'E': return 4;
        case 'F': return 5;
        case 'G': return 7;
        case 'A': return 9;
        case 'B': return 11;
        default: return -1;
    }
}

bool consumeAccidental(std::string_view text, size_t& pos, int& accidental)
{
    if (pos >= text.size()) { return false; }
    if (text[pos] == '#') {
        accidental += 1;
        pos += 1;
        return true;
    }
    if (text[pos] == 'b') {
        accidental -= 1;
        pos += 1;
        return true;
    }
    if (text.substr(pos, kSharp.size()) == kSharp) {
        accidental += 1;
        pos += kSharp.size();
        return true;
    }
    if (text.substr(pos, kFlat.size()) == kFlat) {
        accidental -= 1;
        pos += kFlat.size();
        return true;
    }
    return false;
}

bool parseOctave(std::string_view text, int& octave)
{
    if (text.empty()) {
        octave = 0;
        return true;
    }
    std::string buffer(text);
    char* end = nullptr;
    errno = 0;
    const long value = std::strtol(buffer.c_str(), &end, 10);
    if (errno == ERANGE || end == buffer.c_str() || *end != '\0') { return false; }
    octave = static_cast<int>(value);
    return true;
}

bool useSharpNames(int rootNote, bool majorScale)
{
    if (majorScale) {
        return rootNote == 0 || rootNote == 2 || rootNote == 4 || rootNote == 7 || rootNote == 9 ||
               rootNote == 11 || rootNote == 6 || rootNote == 1;
    }
    return !(rootNote == 0 || rootNote == 2 || rootNote == 3 || rootNote == 5 || rootNote == 7 ||
             rootNote == 8 || rootNote == 10);
}

int floorDiv(int value, int divisor)
{
    const int q = value / divisor;
    const int r = value % divisor;
    if (r != 0 && ((r < 0) != (divisor < 0))) { return q - 1; }
    return q;
}

int floorMod(int value, int divisor)
{ return value - floorDiv(value, divisor) * divisor; }

constexpr char kTonicLetter[12] = {'C', 'C', 'D', 'E', 'E', 'F', 'F', 'G', 'A', 'A', 'B', 'B'};

constexpr int kMajorIntervals[7] = {0, 2, 4, 5, 7, 9, 11};
constexpr int kMinorIntervals[7] = {0, 2, 3, 5, 7, 8, 10};

constexpr char kLetters[7] = {'C', 'D', 'E', 'F', 'G', 'A', 'B'};

int letterIndex(char letter)
{
    for (int i = 0; i < 7; ++i) {
        if (kLetters[i] == letter) { return i; }
    }
    return 0;
}

std::string stemFromLetterAcc(char letter, int accidental)
{
    std::string stem(1, letter);
    if (accidental > 0) {
        for (int i = 0; i < accidental; ++i) {
            stem += "♯";
        }
    }
    else if (accidental < 0) {
        for (int i = 0; i < -accidental; ++i) {
            stem += "♭";
        }
    }
    return stem;
}

}  // namespace

float getVoctFromNote(std::string_view noteName, float onErrorVal)
{
    if (noteName.empty()) { return onErrorVal; }
    const char letter =
        static_cast<char>(std::toupper(static_cast<unsigned char>(noteName.front())));
    const int base = baseSemitone(letter);
    if (base < 0) { return onErrorVal; }

    size_t pos = 1;
    int accidental = 0;
    while (consumeAccidental(noteName, pos, accidental)) {}

    int octave = 0;
    if (!parseOctave(noteName.substr(pos), octave)) { return onErrorVal; }

    int semitone = base + accidental;
    while (semitone < 0) {
        semitone += 12;
        octave -= 1;
    }
    while (semitone >= 12) {
        semitone -= 12;
        octave += 1;
    }

    return static_cast<float>(semitone) / 12.0F + static_cast<float>(octave - 4);
}

std::string getFractionalString(float value, int numerator, int denominator)
{
    if (numerator <= 0 || denominator <= 0) {
        return "0 * " + std::to_string(numerator) + "/" + std::to_string(denominator);
    }
    const int n = static_cast<int>(
        std::round(value * static_cast<float>(denominator) / static_cast<float>(numerator)));
    return std::to_string(n) + " * " + std::to_string(numerator) + "/" +
           std::to_string(denominator);
}

std::string getNoteFromVoct(int rootNote, bool majorScale, int noteNumber)
{
    int noteIndex = noteNumber % 12;
    if (noteIndex < 0) { noteIndex += 12; }

    int octave = noteNumber / 12;
    if (noteNumber < 0 && noteNumber % 12 != 0) { octave -= 1; }
    octave += 4;

    const auto& names = useSharpNames(rootNote, majorScale) ? kSharpNoteNames : kFlatNoteNames;
    return std::string(names[static_cast<size_t>(noteIndex)]) + std::to_string(octave);
}

std::string spellInKey(int noteNumber, int rootNote, KeyMode mode)
{
    const int root = floorMod(rootNote, 12);
    const int pc = floorMod(noteNumber, 12);
    const int* intervals = (mode == KeyMode::Major) ? kMajorIntervals : kMinorIntervals;

    int degree = -1;
    for (int d = 0; d < 7; ++d) {
        if (floorMod(root + intervals[d], 12) == pc) {
            degree = d;
            break;
        }
    }
    if (degree < 0) { return getNoteFromVoct(root, mode == KeyMode::Major, noteNumber); }

    const int li = (letterIndex(kTonicLetter[static_cast<size_t>(root)]) + degree) % 7;
    const char letter = kLetters[li];
    const int letterBase = baseSemitone(letter);
    int accidental = pc - letterBase;
    if (accidental > 6) { accidental -= 12; }
    if (accidental < -6) { accidental += 12; }

    const int octave = 4 + floorDiv(noteNumber - letterBase - accidental, 12);
    return stemFromLetterAcc(letter, accidental) + std::to_string(octave);
}

}  // namespace arr
