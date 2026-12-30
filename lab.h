#ifndef LAB_COORDINATOR_H
#define LAB_COORDINATOR_H

#include "inventory.h"
#include "loan.h"
#include <iosfwd>
#include <string>

class Lab {
    Inventory inventory_;
    LoanBook book_;

    // A saved, already returned loan can be restored only through Storage.
    friend class Storage;
    BorrowResult record(const Loan& loan);
public:
    bool add(const std::string& id, const std::string& name);
    bool rename(const std::string& id, const std::string& name);
    bool setStatus(const std::string& id, EquipmentStatus next);
    void query(const Slot& slot, std::ostream& out, const LocalMinute* clock = nullptr) const;
    BorrowResult reserve(const std::string& id, const std::string& user, const Slot& slot,
                         const LocalMinute* clock = nullptr);
    bool expire(const LocalMinute& now) { return book_.expire(now); }
    bool act(std::size_t n,char action,const LocalMinute& now) { return book_.act(n,action,now); }
    bool giveBack(const std::string& number);
    bool loadTodaySample(const std::string& path, const LocalMinute& now);
    bool save(const std::string& path) const;
    bool load(const std::string& path);
    const Inventory& inventory() const { return inventory_; }
    const LoanBook& loans() const { return book_; }
};

#endif
