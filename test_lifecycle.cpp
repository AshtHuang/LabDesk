#include "lab.h"
#include <cassert>
#include <iostream>
#include <fstream>
int main(){
    Lab l;
    assert(l.add("S","Scope"));
    LocalMinute t{"2027-01-10","09:59"};
    Slot s{t.date,"10:00","11:00"};
    auto book=[&](){return l.reserve("S","Demo",s,&t)==BorrowResult::Accepted;};
    assert(book() && !l.act(1,'P',t) && !l.act(1,'R',t));
    assert(l.act(1,'C',t) && !l.act(1,'C',t) && book());
    t.time="10:00";
    assert(l.act(2,'C',t) && book() && l.act(3,'P',t));
    assert(!l.act(3,'C',t) && !l.act(3,'P',t));
    assert(l.act(3,'R',t) && book());
    t.time="10:14";
    assert(l.act(4,'P',t));
    assert(l.reserve("S","Next",{t.date,"11:00","12:00"},&t)==BorrowResult::Accepted);
    t.time="11:00";
    assert(!l.act(5,'P',t) && l.act(4,'R',t) && l.act(5,'P',t));
    assert(l.act(5,'R',t));
    assert(l.reserve("S","Demo",t.window(),&t)==BorrowResult::Accepted);
    t.time="11:15";
    assert(!l.act(6,'P',t) && !l.loans().hasActive("S"));
    assert(l.reserve("S","Demo",t.window(5),&t)==BorrowResult::Accepted);
    t.time="11:20";
    assert(l.expire(t) && !l.loans().hasActive("S"));
    t.time="23:59";
    assert(l.reserve("S","Demo",t.window(),&t)==BorrowResult::Accepted);
    assert(l.expire({"2027-01-11","00:00"}));
    std::cout<<"PASS pickup boundaries, cancellation, overdue, short slot and midnight\n";
}