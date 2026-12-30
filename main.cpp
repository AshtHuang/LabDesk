#include "lab.h"
#include "portable.h"

#include <iostream>
#include <cstdlib>
#include <string>

using std::string;

static bool ask(const char* label, string& result) {
    std::cout << label << "\n";
    return static_cast<bool>(std::getline(std::cin,result));
}

static bool askSlot(Slot& s, bool live) {
    if (!ask(live ? "Date (YYYY-MM-DD or now):" : "Date (YYYY-MM-DD):",s.date)) return false;
    if (live && s.date == "now") { s = LocalMinute::now().window(); return true; }
    return ask("Start (HH:MM):",s.start) && ask("End (HH:MM):",s.end);
}

int main(int argc, char** argv) {
#ifdef _WIN32
    if(!portable::start()){std::cerr<<"Cannot locate executable folder.\n";return 1;}
#endif
    // Only the original fixed-date test suite opts in through its local batch environment.
    const char* replay = std::getenv("LABDESK_CLASSROOM");
    bool live = !replay || string(replay) != "1";
    if (argc == 2 && string(argv[1]) == "--live") live = true;
    else if (argc == 2 && string(argv[1]) == "--replay") live = false;
    else if (argc != 1) { std::cerr << "Usage: lab_loan [--live|--replay]\n"; return 1; }
    if (live) {
        const auto now = LocalMinute::now();
        std::cout << "Local time: " << now.date << " " << now.time
                  << " (type now for the next hour, capped at midnight)\n";
    }
    Lab lab;  // Starts empty. Choose 6 to explicitly reload an existing file.
    const string path = "lab_state.txt";
    auto saveFile=[&](){
#ifdef _WIN32
        if(!portable::writableSlot()) return false;
#endif
        return lab.save(path);
    };
    auto loadFile=[&](){
#ifdef _WIN32
        if(!portable::regular(L"lab_state.txt"))return false;
#endif
        return lab.load(path);
    };
    string command, id, name;
    while (true) {
        if (!ask("1 Add  2 Query  3 Borrow/Reserve  4 Return  5 Save  6 Load  7 Collect  8 Cancel  0 Exit",command))
            break;
        if(live) lab.expire(LocalMinute::now());
        if (command == "0") break;
        if (command == "1") {
            if (!ask("Equipment ID:",id) || !ask("Equipment name:",name)) break;
            std::cout << (lab.add(id,name) ? "OK added\n" : "REJECT invalid or duplicate equipment\n");
        } else if (command == "2") {
            Slot s;
            if (!askSlot(s,live)) break;
            const auto now=LocalMinute::now();
            lab.query(s,std::cout,live?&now:nullptr);
        } else if (command == "3") {
            Slot s;
            if (!ask("Equipment ID:",id) || !ask("Borrower alias:",name) || !askSlot(s,live)) break;
            const auto now=LocalMinute::now();
            const BorrowResult result = lab.reserve(id,name,s,live?&now:nullptr);
            if (result == BorrowResult::UnknownEquipment)
                std::cout << "REJECT unknown equipment\n";
            else if (result == BorrowResult::Unavailable)
                std::cout << "REJECT equipment unavailable\n";
            else if (result == BorrowResult::Past)
                std::cout << "REJECT start in past\n";
            else if (result == BorrowResult::Overdue)
                std::cout << "REJECT overdue equipment\n";
            else if (result == BorrowResult::Invalid)
                std::cout << "REJECT invalid borrower/date/time\n";
            else if (result == BorrowResult::Accepted)
                std::cout << (live?"OK reserved #":"OK borrowed #") << lab.loans().records().size() << "\n";
            else std::cout << "REJECT overlapping loan\n";
        } else if(command=="7" || command=="8") {
            if(!ask("Loan number:",id)) break;
            bool ok=live && id.size()<=9 && id.find_first_not_of("0123456789")==string::npos &&
                lab.act(std::strtoul(id.c_str(),nullptr,10),command=="7"?'P':'C',LocalMinute::now());
            std::cout<<(ok?(command=="7"?"OK collected\n":"OK cancelled\n"):"REJECT not eligible\n");
        } else if (command == "4") {
            if (!ask("Loan number:",id)) break;
            const bool ok = !live ? lab.giveBack(id) :
                id.size()<=9 && id.find_first_not_of("0123456789")==string::npos &&
                lab.act(std::strtoul(id.c_str(),nullptr,10),'R',LocalMinute::now());
            std::cout << (ok ? "OK returned\n" : "REJECT unknown or closed loan\n");
        } else if (command == "5") {
            std::cout << (saveFile() ? "OK saved\n" : "REJECT save failed\n");
        } else if (command == "6") {
            std::cout << (loadFile() ? "OK loaded\n" : "REJECT load failed; state unchanged\n");
        } else std::cout << "REJECT unknown menu choice\n";
    }
    return 0;
}
