#ifndef LAB_INVENTORY_H
#define LAB_INVENTORY_H

#include <map>
#include <string>
#include <vector>

class LoanBook;
struct Slot;
struct LocalMinute;

enum class EquipmentStatus { Normal, Maintenance, Retired };
struct Equipment { std::string id, name; EquipmentStatus status; };
struct Availability { Equipment item; bool busy, overdue; };
// Counts always cover the whole inventory for the selected slot.
struct InventoryStats {
    std::size_t available, occupied, maintenance, retired;
    std::size_t inStock() const { return available + occupied + maintenance; }
};
struct QueryResult {
    bool valid;
    std::vector<Availability> rows;
    InventoryStats stats;
};

class Inventory {
    std::map<std::string, Equipment> items_;
public:
    bool add(const std::string& id, const std::string& name);
    bool rename(const std::string& id, const std::string& name);
    bool setStatus(const std::string& id, EquipmentStatus next, const LoanBook& book);
    QueryResult queryAvailable(const Slot& slot, const LoanBook& book,
                     const LocalMinute* clock = nullptr) const;
    // Non-owning. Do not retain across load or destruction of the Lab.
    const Equipment* find(const std::string& id) const;
    QueryResult query(const Slot& slot, const LoanBook& book,
                     const LocalMinute* clock = nullptr) const;
    const std::map<std::string, Equipment>& items() const { return items_; }
};

#endif
