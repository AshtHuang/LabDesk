#include "loan.h"
#include <cassert>
#include <iostream>
int main() {
    LoanBook book;
    Slot first{"2027-01-10","11:00","12:00"};
    Slot later{"2027-01-10","12:00","13:00"};
    LocalMinute now{"2027-01-10","10:00"};
    assert(book.append({"S1","A",first,true})==BorrowResult::Accepted);
    assert(book.devicePhase("S1",now)==LoanPhase::Scheduled);
    assert(!book.busy("S1",{now.date,"10:00","11:00"}));
    assert(book.busy("S1",first));
    assert(!book.busy("S2",first));
    assert(book.append({"S1","B",later,true})==BorrowResult::Accepted);
    now.time="11:00";
    assert(book.devicePhase("S1",now)==LoanPhase::Ongoing);
    now.time="12:00";
    assert(book.devicePhase("S1",now)==LoanPhase::Overdue);
    assert(book.close(1));
    assert(book.devicePhase("S1",now)==LoanPhase::Ongoing);
    assert(book.close(2));
    assert(book.devicePhase("S1",now)==LoanPhase::Returned);
    std::cout<<"PASS reservation, adjacency, clock transitions and return\n";
}
