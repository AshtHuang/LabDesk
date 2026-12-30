// Synthetic local minutes: test boundaries without changing the user's clock.
#include "lab.h"
#include <iostream>
#include <cstdlib>
using namespace std;
static void check(bool ok,const char* label) {
    cout<<(ok?"PASS ":"FAIL ")<<label<<endl;
    if (!ok) exit(1);
}
int main() {
    const LocalMinute before{"2028-02-29","09:59"},start{before.date,"10:00"},
        end{before.date,"11:00"},late{before.date,"23:59"},tomorrow{"2028-03-01","00:00"};
    Loan item{"A","Demo",start.window(),true};
    check(item.phase(before)==LoanPhase::Scheduled,"future reservation");
    check(item.phase(start)==LoanPhase::Ongoing,"exact start");
    check(item.phase(end)==LoanPhase::Overdue,"exact end is overdue");
    check(item.phase(tomorrow)==LoanPhase::Overdue,"next day overdue");
    item.active=false;
    check(item.phase(tomorrow)==LoanPhase::Returned,"returned stays returned");
    check(late.window().end=="24:00" && late.window().valid(),"cap duration at midnight");
    check(tomorrow.window().end=="01:00","new day hour");
    Loan midnight{"A","Demo",late.window(),true};
    check(midnight.phase(late)==LoanPhase::Ongoing && midnight.phase(tomorrow)==LoanPhase::Overdue,
          "midnight status transition");
    Lab lab;
    lab.add("A","Meter");
    check(lab.reserve("A","Demo",before.window(),&start)==BorrowResult::Past,"one minute past");
    check(lab.reserve("A","Demo",start.window(),&start)==BorrowResult::Accepted && lab.act(1,'P',start),"current minute and pickup");
    check(lab.reserve("A","Other",end.window(),&start)==BorrowResult::Accepted,"existing adjacent reservation");
    check(lab.reserve("A","Other",tomorrow.window(),&end)==BorrowResult::Overdue &&
          lab.loans().records().size()==2,"overdue blocks new only");
    check(lab.inventory().queryAvailable(tomorrow.window(),lab.loans(),&end).rows.empty(),
          "overdue filtered");
    check(lab.giveBack("1") && lab.loans().busy("A",end.window()) &&
          lab.reserve("A","Other",tomorrow.window(),&end)==BorrowResult::Accepted,"return preserves later booking");
    check(lab.loadTodaySample("sample.lab",late) && lab.loans().records().at(1).slot.end=="24:00",
          "late-night sample");
}
