#include "inventory.h"
#include "field.h"
#include "loan.h"

#include <utility>

using std::string;

bool Inventory::add(const string& id, const string& name) {
    if (!field(id) || !field(name)) return false;
    return items_.insert(std::make_pair(id, Equipment{id, name, EquipmentStatus::Normal})).second;
}

bool Inventory::rename(const string& id, const string& name) {
    auto it = items_.find(id);
    if (it == items_.end() || !field(name)) return false;
    it->second.name = name;
    return true;
}

bool Inventory::setStatus(const string& id, EquipmentStatus next, const LoanBook& book) {
    auto it = items_.find(id);
    if (it == items_.end() || it->second.status == next)
        return false;

    if (next != EquipmentStatus::Normal && book.hasActive(id))
        return false;

    it->second.status = next;
    return true;

}

const Equipment* Inventory::find(const string& id) const {
    const auto it = items_.find(id);
    return it == items_.end() ? nullptr : &it->second;
}

QueryResult Inventory::query(const Slot& slot, const LoanBook& book,
                                   const LocalMinute* clock) const {
    QueryResult result{slot.valid(), {}, {}};
    if (!result.valid) return result;
    for (const auto& entry : items_) {
        const Equipment& e = entry.second;
        const bool busy = book.busy(e.id, slot);
        const bool overdue = clock && book.hasOverdue(e.id, *clock);
        result.rows.push_back(Availability{e, busy, overdue});
        if (e.status == EquipmentStatus::Retired) {
            ++result.stats.retired;
        } else if (e.status == EquipmentStatus::Maintenance) {
            ++result.stats.maintenance;
        } else if (busy || overdue) {
            ++result.stats.occupied;
        } else {
            ++result.stats.available;
        }
    }
    return result;
}

QueryResult Inventory::queryAvailable(const Slot& slot, const LoanBook& book,
                                   const LocalMinute* clock) const {
    const QueryResult all = query(slot, book, clock);
    QueryResult result{all.valid, {}, all.stats};
    for(const auto& row : all.rows){
        if (row.item.status == EquipmentStatus::Normal
            && !row.busy
            && !row.overdue) {
            result.rows.push_back(row);
        }
    }

    return result;
}
