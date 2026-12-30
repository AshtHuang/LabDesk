#ifndef LAB_LOAN_H
#define LAB_LOAN_H

#include <cstddef>
#include <string>
#include <vector>

struct Slot {
    std::string date, start, end;
    bool valid() const;
    // Both slots must already be valid, including zero-padded HH:MM.
    bool overlaps(const Slot& other) const;
};

// A clock snapshot is supplied explicitly so replay and file validation stay deterministic.
struct LocalMinute {
    std::string date, time;
    static LocalMinute now(int* seconds = nullptr);
    Slot window(int duration = 60) const;
    bool afterStart(const Slot& s) const;
};

enum class LoanPhase { Scheduled, Ongoing, Overdue, Returned, Ready, Expired, Cancelled, Early };
struct Loan {
    std::string equipment, borrower;
    Slot slot;
    bool active;
    char state; // 1/0 legacy, P pending, A collected, C cancelled, X expired, E early return
    Loan(std::string id, std::string user, Slot s, bool open, char code=0)
        :equipment(id),borrower(user),slot(s),active(open),state(code?code:(open?'1':'0')) {}
    LoanPhase phase(const LocalMinute& clock) const;
};

enum class BorrowResult { Accepted, UnknownEquipment, Unavailable, Past, Overdue, Invalid, Overlap };

class LoanBook {
    std::vector<Loan> loans_;  // Stable number = index + 1. Never erase history.
public:
    LoanPhase devicePhase(const std::string& equipment, const LocalMinute& clock) const;
    bool hasActive(const std::string& equipment) const;
    bool hasOverdue(const std::string& equipment, const LocalMinute& clock) const;
    bool busy(const std::string& equipment, const Slot& wanted) const;
    BorrowResult append(const Loan& loan);
    bool expire(const LocalMinute& now);
    bool act(std::size_t number, char action, const LocalMinute& now);
    bool close(std::size_t number);
    bool closeNumber(const std::string& text);
    const std::vector<Loan>& records() const { return loans_; }
};

#endif
