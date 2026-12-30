// Run in an isolated directory. Fixtures use fictional data only.
#include "lab.h"
#include <iostream>
#include <fstream>
#include <cstdlib>
using namespace std;
using Status = EquipmentStatus;

static void check(bool ok, const string& label) {
    cout << (ok ? "PASS " : "FAIL ") << label << endl;
    if (!ok) exit(1);
}

int main() {
    Lab lab;
    const Slot t{"2027-01-10","10:00","11:00"};
    auto available = [&]() { return lab.inventory().queryAvailable(t, lab.loans()); };
    check(available().valid && available().rows.empty(), "empty inventory");
    check(lab.load("sample.lab"), "legacy LAB1 import");
    auto initial = available();
    string ids;
    for (const auto& row : initial.rows) ids += row.item.id;
    check(initial.valid && ids == "S2S3S5S6", "independent devices by ID");
    check(initial.stats.inStock()==6 && initial.stats.available==4 &&
          initial.stats.occupied==2, "unfiltered statistics");
    auto invalid = lab.inventory().queryAvailable({t.date,t.end,t.start},lab.loans());
    check(!invalid.valid && invalid.rows.empty(), "invalid slot");
    check(lab.rename("S2","Meter") && !lab.rename("S2","bad|name") &&
          !lab.rename("S9","Other") && lab.inventory().find("S2")->name=="Meter", "rename guard");
    check(!lab.setStatus("S1",Status::Maintenance) && !lab.setStatus("S1",Status::Retired)
          && !lab.setStatus("X",Status::Retired), "outstanding loans protected");
    check(lab.setStatus("S2",Status::Maintenance) && !lab.setStatus("S2",Status::Maintenance)
          && available().rows.size()==3, "maintenance exclusion");
    check(lab.reserve("S2","Z",t)==BorrowResult::Unavailable, "block maintenance loan");
    check(lab.setStatus("S2",Status::Normal) && available().rows.size()==4,"repair complete");
    check(lab.giveBack("1") && lab.setStatus("S1",Status::Retired) &&
          !lab.add("S1","new"), "retire preserves ID");
    check(lab.reserve("S1","Z",t)==BorrowResult::Unavailable, "block retired loan");
    check(lab.setStatus("S2",Status::Maintenance) && lab.save("first.lab"), "save LAB2");
    Lab copy;
    check(copy.load("first.lab") && copy.inventory().find("S2")->name=="Meter"
          && !copy.loans().records().at(0).active && copy.loans().records().size()==2,
          "returned history survives retirement");
    auto info = copy.inventory().queryAvailable(t,copy.loans());
    check(info.stats.retired==1 && info.stats.maintenance==1 && info.stats.occupied==1 &&
          info.stats.inStock()==5 && info.rows.size()==3 && info.stats.available==3, "status partition");
    for (string body : {"E|S1|Meter|X\n","E|S1|Meter\n","E|S1|Meter|M\nL|S1|A|2027-01-10|10:00|11:00|1\n",
                        "E|S1|Meter|R\nL|S1|A|2027-01-10|10:00|11:00|1\n"}) {
        ofstream("bad.lab") << "LAB2\n" << body << "END\n";
        check(!copy.load("bad.lab") && copy.save("after.lab"),"reject malformed LAB2");
        ifstream a("first.lab",ios::binary), b("after.lab",ios::binary);
        check(string(istreambuf_iterator<char>(a),{})==string(istreambuf_iterator<char>(b),{}),
              "identical state after rejection");
    }
    check(copy.setStatus("S1",Status::Normal) && copy.setStatus("S2",Status::Normal)
          && copy.save("first.lab"),"restore and overwrite");
    string version;
    ifstream("first.lab") >> version;
    check(version=="LAB1" && lab.load("first.lab") && available().rows.size()==5,"legacy export restored");
    check(lab.reserve("S1","Z",{"2030-01-10",t.start,t.end})==BorrowResult::Accepted &&
          !lab.setStatus("S1",Status::Maintenance) && available().rows.size()==5,"future reservation");
    Lab single;
    single.add("A","Meter");
    single.setStatus("A",Status::Maintenance);
    auto zero = single.inventory().queryAvailable(t,single.loans());
    check(zero.valid && zero.rows.empty(), "valid but no available devices");
}
