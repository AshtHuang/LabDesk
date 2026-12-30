#include "lab.h"
#include "storage.h"
#include <ostream>
#include <utility>

using std::string;

bool Lab::add(const string& id, const string& name) {
    return inventory_.add(id, name);
}

bool Lab::rename(const string& id, const string& name) {
    return inventory_.rename(id, name);
}

bool Lab::setStatus(const string& id, EquipmentStatus next) {
    return inventory_.setStatus(id, next, book_);
}

BorrowResult Lab::record(const Loan& loan) {
    const Equipment* e = inventory_.find(loan.equipment);
    if (!e) return BorrowResult::UnknownEquipment;
    if (loan.active && e->status != EquipmentStatus::Normal)
        return BorrowResult::Unavailable;
    return book_.append(loan);
}

BorrowResult Lab::reserve(const string& id, const string& user, const Slot& slot,
                          const LocalMinute* clock) {
    // Applies only to new requests. Restoring history goes through record directly.
    if (clock) {
        expire(*clock);
        if (!slot.valid()) return BorrowResult::Invalid;
        if (clock->afterStart(slot)) return BorrowResult::Past;
        if (book_.hasOverdue(id, *clock)) return BorrowResult::Overdue;
    }
    return record(Loan{id, user, slot, true, clock?'P':'1'});
}

bool Lab::giveBack(const string& number) {
    return book_.closeNumber(number);
}

void Lab::query(const Slot& slot, std::ostream& out, const LocalMinute* clock) const {
    const QueryResult result = inventory_.query(slot, book_, clock);
    if (!result.valid) { out << "REJECT invalid date/time\n"; return; }
    for (const auto& row : result.rows) {
        out << row.item.id << " " << row.item.name << ": "
            << (row.item.status == EquipmentStatus::Maintenance ? "MAINTENANCE" :
                row.item.status == EquipmentStatus::Retired ? "RETIRED" :
                row.overdue ? "OVERDUE" : row.busy ? "BUSY" : "FREE") << "\n";
    }
    if (result.rows.empty()) out << "No equipment\n";
    out << "Active loan numbers:\n";
    const auto& list = book_.records();
    for (std::size_t i = 0; i < list.size(); ++i) {
        const auto& loan = list[i];
        if (loan.active)
            out << "#" << (i+1) << " " << loan.equipment << " "
                << loan.borrower << " " << loan.slot.date << " "
                << loan.slot.start << "-" << loan.slot.end;
        if (loan.active && clock) {
            const auto phase = loan.phase(*clock);
            out << (phase == LoanPhase::Overdue ? " OVERDUE" :
                    phase == LoanPhase::Ready ? " READY" : phase == LoanPhase::Scheduled ? " SCHEDULED" : " IN USE");
        }
        if (loan.active) out << "\n";
    }
}

// Only the bundled example is rebased. A normal load never changes dates.
bool Lab::loadTodaySample(const string& path, const LocalMinute& now) {
    Lab sample, today;
    if (!sample.load(path)) return false;
    for (const auto& pair : sample.inventory().items()) {
        if (!today.add(pair.first, pair.second.name)) return false;
    }
    if (today.reserve("S1", "StudentA", now.window()) != BorrowResult::Accepted ||
        today.reserve("S4", "StudentB", now.window(30)) != BorrowResult::Accepted)
        return false;
    *this = std::move(today);
    return true;
}

bool Lab::save(const string& path) const {
    return Storage::save(*this, path);
}

bool Lab::load(const string& path) {
    return Storage::load(*this, path);
}
