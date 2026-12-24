#include <string>

std::string midiNoteName(int key, bool flats) {
    if (key < 0 || key > 127) return {};
    const char* sharps[] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    const char* flatNames[] = {"C","Db","D","Eb","E","F","Gb","G","Ab","A","Bb","B"};
    return std::string((flats ? flatNames : sharps)[key%12]) + std::to_string(key/12-1);
}
