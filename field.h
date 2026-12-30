#ifndef LAB_FIELD_H
#define LAB_FIELD_H

#include <string>

// Shared by equipment registration and loan validation. LAB1 uses | as separator.
inline bool field(const std::string& s) {
    return s.find_first_not_of(' ') != std::string::npos && s.size() <= 80 &&
           s.find_first_of("|\r\n\t") == std::string::npos;
}

#endif
