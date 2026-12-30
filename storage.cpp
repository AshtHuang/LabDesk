#include "storage.h"
#include "lab.h"

#include <cstdio>
#include <fstream>
#include <sstream>
#include <utility>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#endif

using std::string;

bool Storage::save(const Lab& lab, const string& path) {
    // Finish the temporary file before replacing the previous save.
    const string tmp = path + ".tmp";
    std::ofstream out(tmp.c_str(), std::ios::binary | std::ios::trunc);
    if (!out) return false;
    bool extended = false;
    for (const auto& entry : lab.inventory().items())
        if (entry.second.status != EquipmentStatus::Normal) extended = true;
    bool lifecycle=false;
    for(const auto& l:lab.loans().records()) if(l.state!='0' && l.state!='1') lifecycle=true;
    extended=extended||lifecycle;
    out << (lifecycle ? "LAB3\n" : extended ? "LAB2\n" : "LAB1\n");
    for (const auto& entry : lab.inventory().items()) {
        const Equipment& e = entry.second;
        out << "E|" << e.id << "|" << e.name;
        if (extended) out << (e.status == EquipmentStatus::Maintenance ? "|M" :
                              e.status == EquipmentStatus::Retired ? "|R" : "|N");
        out << "\n";
    }
    for (const auto& l : lab.loans().records())
        out << "L|" << l.equipment << "|" << l.borrower << "|"
            << l.slot.date << "|" << l.slot.start << "|" << l.slot.end
            << "|" << l.state << "\n";
    out << "END\n";
    out.close();
    if (!out) { std::remove(tmp.c_str()); return false; }
#ifdef _WIN32
    const bool replaced = MoveFileExA(tmp.c_str(), path.c_str(),
        MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    const bool replaced = std::rename(tmp.c_str(), path.c_str()) == 0;
#endif
    if (!replaced) std::remove(tmp.c_str());
    return replaced;
}

// Binary input prevents Windows text mode from hiding bytes after Ctrl+Z.
// Accept both original LF saves and files with CRLF line endings.
static bool readLine(std::istream& in, string& line) {
    if (!std::getline(in, line)) return false;
    if (!in.eof() && !line.empty() && line.back() == '\r') line.pop_back();
    return true;
}

bool Storage::load(Lab& lab, const string& path) {
    std::ifstream in(path.c_str(), std::ios::binary);
    string line;
    if (!readLine(in, line) || (line != "LAB1" && line != "LAB2" && line != "LAB3")) return false;
    const bool lifecycle=line=="LAB3";
    const bool extended = lifecycle || line == "LAB2";
    bool hasState = false;
    Lab candidate;
    bool done = false;
    while (readLine(in, line)) {
        if (line == "END") { done = true; break; }
        if (line.size() > 256 || line.empty() || line.back() == '|') return false;
        std::istringstream row(line);
        std::vector<string> f;
        string s;
        while (std::getline(row, s, '|')) f.push_back(s);
        if (f.size() == (extended ? 4u : 3u) && f[0] == "E") {
            if (!candidate.add(f[1], f[2])) return false;
            if (extended && f[3] != "N") {
                if (f[3] != "M" && f[3] != "R") return false;
                const EquipmentStatus next = f[3] == "M" ? EquipmentStatus::Maintenance
                                                        : EquipmentStatus::Retired;
                if (!candidate.setStatus(f[1], next)) return false;
                hasState = true;
            }
        } else if (f.size() == 7 && f[0] == "L") {
            if(f[6].size()!=1 || string(lifecycle?"01PACXE":"01").find(f[6])==string::npos) return false;
            Loan loan{f[1], f[2], Slot{f[3], f[4], f[5]}, f[6]=="1" || f[6]=="P" || f[6]=="A",f[6][0]};
            if (candidate.record(loan) != BorrowResult::Accepted) return false;
        } else return false;
    }
    if (!done || std::getline(in, line) || !in.eof() || in.bad()) return false;
    // LAB2 is reserved for files with at least one maintenance/retirement row.
    if (extended && !lifecycle && !hasState) return false;
    lab = std::move(candidate);
    return true;
}
