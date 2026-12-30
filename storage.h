#ifndef LAB_STORAGE_H
#define LAB_STORAGE_H

#include <string>
class Lab;

class Storage {
public:
    static bool save(const Lab& lab, const std::string& path);
    static bool load(Lab& lab, const std::string& path);
};

#endif
