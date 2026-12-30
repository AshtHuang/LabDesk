#include "loan.h"
#include "field.h"
#include <algorithm>
#include <cstdio>
#include <ctime>

using std::string;

static int digits(const string& s, std::size_t pos, std::size_t n) {
    if (pos > s.size() || n > s.size() - pos) return -1;
    int x = 0;
    for (std::size_t i = pos; i < pos + n; ++i) {
        if (s[i] < '0' || s[i] > '9') return -1;
        x = x * 10 + s[i] - '0';
    }
    return x;
}

static bool dateOK(const string& s) {
    if (s.size() != 10 || s[4] != '-' || s[7] != '-') return false;
    const int y = digits(s, 0, 4), m = digits(s, 5, 2), d = digits(s, 8, 2);
    if (y < 1 || m < 1 || m > 12 || d < 1) return false;
    const int days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    const bool leap = y % 4 == 0 && (y % 100 != 0 || y % 400 == 0);
    return d <= days[m - 1] + (m == 2 && leap ? 1 : 0);
}

static int minutes(const string& s, bool end) {
    if (s.size() != 5 || s[2] != ':') return -1;
    int h = digits(s, 0, 2), m = digits(s, 3, 2);
    if (end && h == 24 && m == 0) return 1440;
    return h >= 0 && h < 24 && m >= 0 && m < 60 ? h*60+m : -1;
}

LocalMinute LocalMinute::now(int* seconds) {
    const std::time_t raw = std::time(nullptr);
    const std::tm local = *std::localtime(&raw);
    if (seconds) *seconds = local.tm_sec;
    char day[16], clock[12];
    std::strftime(day, sizeof day, "%Y-%m-%d", &local);
    std::strftime(clock, sizeof clock, "%H:%M", &local);
    return {day, clock};
}

Slot LocalMinute::window(int duration) const {
    const int start = minutes(time, false);
    if (start < 0 || duration <= 0) return {date, time, ""};
    const int finish = start + std::min(1440 - start, duration);
    char end[12];
    std::snprintf(end, sizeof end, "%02d:%02d", finish / 60, finish % 60);
    return {date, time, end};
}

bool LocalMinute::afterStart(const Slot& s) const {
    return date > s.date || (date == s.date && time > s.start);
}

LoanPhase Loan::phase(const LocalMinute& clock) const {
    if (state=='C') return LoanPhase::Cancelled;
    if (state=='X') return LoanPhase::Expired;
    if (state=='E') return LoanPhase::Early;
    if (!active) return LoanPhase::Returned;
    if (state!='A' && (clock.date < slot.date || (clock.date == slot.date && clock.time < slot.start)))
        return LoanPhase::Scheduled;
    if (state=='P') {
        const string deadline=std::min(slot.end, LocalMinute{slot.date,slot.start}.window(15).end);
        return clock.date==slot.date && clock.time<deadline ? LoanPhase::Ready : LoanPhase::Expired;
    }
    if (clock.date < slot.date || (clock.date == slot.date && clock.time < slot.end)) return LoanPhase::Ongoing;
    return LoanPhase::Overdue;
}

bool Slot::valid() const {
    int a = minutes(start, false), b = minutes(end, true);
    return dateOK(date) && a >= 0 && b > a;
}
bool Slot::overlaps(const Slot& other) const {
    // Called only on validated slots. Half-open: [start, end).
    return date == other.date && start < other.end && other.start < end;
}

// Maintenance and retirement cannot invalidate even a future reservation.
// Returned is the idle fallback when no active records exist.
LoanPhase LoanBook::devicePhase(const string& equipment, const LocalMinute& clock) const {
    LoanPhase state = LoanPhase::Returned;
    for (const auto& l : loans_) {
        if (!l.active || l.equipment != equipment) continue;
        LoanPhase p = l.phase(clock);
        if (p == LoanPhase::Overdue) return p;
        if (p == LoanPhase::Ongoing || (p==LoanPhase::Ready && state!=LoanPhase::Ongoing) || state == LoanPhase::Returned) state = p;
    }
    return state;
}

bool LoanBook::hasActive(const string& equipment) const {
    for (const auto& loan : loans_)
        if (loan.active && loan.equipment == equipment) return true;
    return false;
}

bool LoanBook::hasOverdue(const string& equipment, const LocalMinute& clock) const {
    for (const auto& loan : loans_)
        if (loan.equipment == equipment && loan.phase(clock) == LoanPhase::Overdue) return true;
    return false;
}

bool LoanBook::busy(const string& equipment, const Slot& wanted) const {
    for (const auto& loan : loans_)
        if (loan.active && loan.equipment == equipment &&
            loan.slot.overlaps(wanted)) return true;
    return false;
}

BorrowResult LoanBook::append(const Loan& loan) {
    if (!field(loan.borrower) || !loan.slot.valid()) return BorrowResult::Invalid;
    if (loan.active && busy(loan.equipment, loan.slot)) return BorrowResult::Overlap;
    loans_.push_back(loan);
    return BorrowResult::Accepted;
}

bool LoanBook::expire(const LocalMinute& now) {
    bool changed=false;
    for(auto& l:loans_) if(l.active && l.phase(now)==LoanPhase::Expired) {
        l.active=false; l.state='X'; changed=true;
    }
    return changed;
}

bool LoanBook::act(std::size_t n, char action, const LocalMinute& now) {
    expire(now);
    if(!n || n>loans_.size()) return false;
    Loan& l=loans_[n-1];
    if(!l.active) return false;
    LoanPhase p=l.phase(now);
    if(action=='P' && p==LoanPhase::Ready && !hasOverdue(l.equipment,now)) {
        l.state='A'; return true;
    }
    if(action=='C' && (p==LoanPhase::Ready || p==LoanPhase::Scheduled) && l.state!='A')
        l.state='C';
    else if(action=='R' && (p==LoanPhase::Ongoing || p==LoanPhase::Overdue))
        l.state=p==LoanPhase::Ongoing?'E':'0';
    else return false;
    l.active=false;
    return true;
}

bool LoanBook::close(std::size_t number) {
    if (number == 0 || number > loans_.size() || !loans_[number-1].active)
        return false;
    if(loans_[number-1].state=='P') return false;
    loans_[number-1].state='0';
    loans_[number-1].active = false;
    return true;
}

bool LoanBook::closeNumber(const string& text) {
    const int number = text.size() <= 9 ? digits(text, 0, text.size()) : -1;
    return number > 0 && close(static_cast<std::size_t>(number));
}
