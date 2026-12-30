// Win32 desktop entry. Compile separately from main.cpp (see build_gui.bat).
#include "desktop_style.h"
#include "lab.h"
#include "archives.h"
#include <utility>
#include <cwctype>
#include <cstdio>
#include <vector>

namespace {
using namespace ui;
using std::to_wstring;

enum Id { HOME=101, HISTORY, FILES, ADD, SAVE, LOAD, APPLY, CALENDAR, MONTH,
          SUBMIT, BACK, PREV, NEXT, SAMPLE, FILTER, CLEAR,
          GUEST, ADMIN, SWITCH_MODE, MANAGE, AVAILABLE, REPAIR, RETIRE, RESTORE, NOW_SLOT, TODAY_SAMPLE,
          IMPORT_SLOT, NEW_SLOT, AS_SLOT, SLOTS, SLOT_NAME,
          WHEN=201, START, END_TIME,
          SEARCH, EQUIP_ID, NAME, PERSON, ADVANCE=250, ACTION=300, CANCEL_ROW=500 };
enum Page { Overview, Records, Archive, Register, Borrow, Welcome, Stock, Edit };
enum Kind { Plain, Primary, Sidebar, Row, Secondary, Selected };
const int side=192, left=220;
const wchar_t* titles[]={L"器材总览",L"借还记录",L"本地存档",L"新增器材",L"预约器材",L"选择模式",L"库存管理",L"管理器材"};
struct Button { Kind style; wchar_t icon; COLORREF bg; };
struct Entry { string id; size_t number; wstring name,detail; bool flag; EquipmentStatus state; LoanPhase phase; };

wstring lower(wstring s) {
    if(!s.empty()) CharLowerBuffW(&s[0],static_cast<DWORD>(s.size()));
    return s;
}
wstring dateText(SYSTEMTIME d) {
    wchar_t s[24];
    swprintf(s,24,L"%04u-%02u-%02u",unsigned(d.wYear),unsigned(d.wMonth),unsigned(d.wDay));
    return s;
}
class Desktop {
    HWND win=nullptr;
    Fonts fonts;
    Lab lab;
    wstring slotName;
    std::vector<wstring> slotNames;
    Page page=Overview;
    std::map<int,HWND> controls;
    std::map<int,Button> buttons;
    std::vector<Entry> rows;
    Slot applied;
    LocalMinute real;
    int seconds=0;
    bool following=true, classroom=false, editingTime=false;
    string lesson="10:00";
    size_t overdue=0;
    LocalMinute reference() const {
        return classroom ? LocalMinute{"2027-01-10",lesson} : real;
    }
    static bool same(const Slot& a,const Slot& b) {
        return a.date==b.date && a.start==b.start && a.end==b.end;
    }
    void fillTime(const Slot& s) {
        editingTime=true;
        SetWindowTextW(control(WHEN),wide(s.date).c_str());
        SetWindowTextW(control(START),wide(s.start).c_str());
        SetWindowTextW(control(END_TIME),wide(s.end).c_str());
        editingTime=false;
    }
    wstring timeLabel() const {
        return wide(real.time)+L":"+(seconds<10?L"0":L"")+to_wstring(seconds);
    }
    void refreshClock() {
        if(!ready) return;
        LocalMinute next=LocalMinute::now(&seconds);
        bool advanced=next.date!=real.date || next.time!=real.time;
        real=next;
        if(advanced && !classroom) {
            if(devices() && following) {
                if(control(MONTH) || !same(current(),applied)) following=false;
                else {
                    applied=real.window();
                    fillTime(applied);
                }
            }
            if(!control(MONTH)) {
                rebuildRows();
                if(list()) layout();
            }
            InvalidateRect(win,nullptr,FALSE);
        } else {
            RECT area=page==Welcome?RECT{0,height-82,width/2,height}:
                                    RECT{0,height-263,side,height-180};
            InvalidateRect(win,&area,FALSE);
        }
    }
    wstring search,notice;
    string selected;
    int width=1160,height=760,first=0,capacity=5,hover=0;
    size_t total=0,active=0;
    InventoryStats counts{};
    bool admin=false,onlyAvailable=false;
    bool dirty=false,failed=false,onlyActive=false,ready=false;
    bool devices() const { return page==Overview || page==Stock; }
    bool list() const { return devices() || page==Records; }
    bool actionable(const Entry& e) const {
        return page==Stock || (page==Overview ? e.state==EquipmentStatus::Normal && e.phase!=LoanPhase::Overdue : e.flag);
    }
    int tableTop() const {return devices()?287:172;}
    int right() const {return width-28;}
    int span() const {return right()-left;}
    HWND control(int id) const {auto it=controls.find(id);return it==controls.end()?nullptr:it->second;}
    wstring read(int id) {return value(control(id));}
    HWND make(int id,LPCWSTR cls,const wstring& s,DWORD style,int x,int y,int w,int h) {
        HWND c=control(id);
        if (!c) {
            c=CreateWindowExW(0,cls,s.c_str(),WS_CHILD|WS_VISIBLE|WS_TABSTOP|style,x,y,w,h,
                win,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
            controls[id]=c;
            SendMessageW(c,WM_SETFONT,(WPARAM)fonts.get(15),TRUE);
        } else MoveWindow(c,x,y,w,h,TRUE);
        return c;
    }
    void btn(int id,const wstring& s,int x,int y,int w,int h,Kind style=Plain,
             wchar_t icon=0,COLORREF bg=white) {
        buttons[id]={style,icon,bg};
        HWND c=make(id,L"BUTTON",s,BS_OWNERDRAW,x,y,w,h);
        if (value(c)!=s) SetWindowTextW(c,s.c_str());
        InvalidateRect(c,nullptr,FALSE);
    }
    void input(int id,int x,int y,int w,const wstring& initial,const wchar_t* hint) {
        HWND c=make(id,L"EDIT",initial,ES_AUTOHSCROLL,x+11,y+9,w-22,24);
        SendMessageW(c,EM_SETCUEBANNER,TRUE,(LPARAM)hint);
    }
    void timeInputs(int x,int y) {
        input(WHEN,x,y,142,wide(applied.date),L"YYYY-MM-DD");
        btn(CALENDAR,L"日历",x+145,y,39,41,Secondary,0,white);
        input(START,x+196,y,84,wide(applied.start),L"HH:MM");
        input(END_TIME,x+312,y,84,wide(applied.end),L"HH:MM");
    }
    Slot current() {return {utf8(read(WHEN)),utf8(read(START)),utf8(read(END_TIME))};}
    void remove(int id) {
        if (control(id)) DestroyWindow(control(id));
        controls.erase(id); buttons.erase(id);
    }
    void hideCalendar() {remove(MONTH);}
    void calendar() {
        if(control(MONTH)){hideCalendar();return;}
        if(devices() && following) {
            following=false;
            btn(NOW_SLOT,L"回到现在",admin?right()-511:right()-263,
                27,119,40,Plain,0xE823,paper);
            InvalidateRect(win,nullptr,FALSE);
        }
        HWND c=make(MONTH,MONTHCAL_CLASSW,L"",MCS_NOTODAY,0,0,230,210);
        RECT box={},ref={};
        MonthCal_GetMinReqRect(c,&box);
        GetWindowRect(control(WHEN),&ref);
        MapWindowPoints(nullptr,win,(LPPOINT)&ref,2);
        Slot chosen={utf8(read(WHEN)),"00:00","01:00"};
        if (chosen.valid()) {
            SYSTEMTIME d={};
            d.wYear=std::stoi(chosen.date.substr(0,4));
            d.wMonth=std::stoi(chosen.date.substr(5,2));
            d.wDay=std::stoi(chosen.date.substr(8,2));
            MonthCal_SetCurSel(c,&d);
        }
        SetWindowPos(c,HWND_TOP,ref.left-10,std::min<int>(height-box.bottom-5,ref.bottom+12),
                     box.right+12,box.bottom,SWP_SHOWWINDOW);
        SetFocus(c);
    }
    void rebuildRows() {
        rows.clear(); active=0;overdue=0;
        if(lab.expire(reference())) dirty=true;
        const auto& log=lab.loans().records();
        const auto clock=reference();
        for(const auto& l:log) if(l.active) {
            ++active;
            if(l.phase(clock)==LoanPhase::Overdue) ++overdue;
        }
        total=lab.inventory().items().size();
        const wstring needle=lower(search);
        if(devices()) {
            auto query=onlyAvailable ? lab.inventory().queryAvailable(applied,lab.loans(),&clock)
                                     : lab.inventory().query(applied,lab.loans(),&clock);
            counts=query.stats;
            for(const auto& r:query.rows) {
                if(page==Overview && r.item.status==EquipmentStatus::Retired) continue;
                if(lower(wide(r.item.id+" "+r.item.name)).find(needle)==wstring::npos) continue;
                rows.push_back({r.item.id,0,wide(r.item.name),L"",r.busy,r.item.status,
                    lab.loans().devicePhase(r.item.id,clock)});
            }
        } else if(page==Records) {
            for(size_t i=log.size();i>0;--i) {
                const Loan& l=log[i-1];
                if(onlyActive && !l.active) continue;
                if(lower(wide(l.equipment+" "+l.borrower+" #"+std::to_string(i))).find(needle)==wstring::npos)
                    continue;
                rows.push_back({l.equipment,i,wide(l.borrower),
                    wide(l.slot.date+"   "+l.slot.start+" - "+l.slot.end),l.active,EquipmentStatus::Normal,l.phase(clock)});
            }
        }
    }
    void layout() {
        if(!ready) return;
        hideCalendar();
        if(page==Welcome) {
            int x=width/2+64,y=height/2;
            btn(GUEST,L"普通用户",x,y-65,342,60,Primary,0xE77B);
            btn(ADMIN,L"管理员",x,y+50,342,60,Plain,0xE713);
            InvalidateRect(win,nullptr,FALSE);
            return;
        }
        btn(SWITCH_MODE,L"切换身份",14,height-179,164,44,Sidebar,0xE8AB,navy);
        btn(HOME,L"器材总览",14,124,164,46,Sidebar,0xECA5,navy);
        btn(HISTORY,L"借还记录",14,180,164,46,Sidebar,0xE81C,navy);
        if(admin) {
            btn(MANAGE,L"库存管理",14,236,164,46,Sidebar,0xE8F1,navy);
            btn(FILES,L"本地存档",14,292,164,46,Sidebar,0xE8B7,navy);
        }
        if(list()) {
            if(admin) {
                btn(SAVE,L"保存",right()-238,27,94,40,Plain,0xE74E,paper);
                btn(ADD,L"新增器材",right()-132,27,132,40,Primary,0xE710,paper);
            }
            if(devices()) {
                int x=admin?right()-380:right()-132;
                btn(NOW_SLOT,following?L"实时跟随":L"回到现在",x-131,27,119,40,
                    following?Selected:Plain,0xE823,paper);
                btn(AVAILABLE,onlyAvailable?L"仅可借  ✓":L"仅看可借",x,27,132,40,
                    onlyAvailable?Selected:Plain,0xE71C,paper);
                timeInputs(left+16,210);
                input(SEARCH,left+475,210,span()-593,search,L"搜索编号或名称");
                btn(APPLY,L"查询",right()-96,210,80,41,Primary);
            } else {
                if(classroom) btn(ADVANCE,L"课堂 +15 分钟",right()-(admin?400:160),20,142,38,Secondary);
                btn(FILTER,onlyActive?L"仅活动记录":L"全部记录",left+16,102,123,40,Selected,0xE71C);
                input(SEARCH,left+185,102,span()-303,search,L"搜索借用编号、器材编号或借用者");
                btn(APPLY,L"搜索",right()-96,102,80,41,Primary);
            }
            int top=tableTop();
            capacity=std::max(1,(height-top-134)/52);
            int n=static_cast<int>(rows.size());
            first=std::min(first,(std::max(n-1,0)/capacity)*capacity);
            first=first/capacity*capacity;
            for(int i=0;i<capacity && first+i<n;++i) {
                const Entry& e=rows[first+i];
                if(actionable(e))
                    btn(ACTION+i,page==Stock?L"管理":page==Overview?(e.flag?L"另选时段":L"预约"):e.phase==LoanPhase::Ready?L"确认领取":e.phase==LoanPhase::Scheduled?L"取消预约":e.phase==LoanPhase::Ongoing?L"提前归还":L"归还",
                        right()-111,top+52+i*52,90,32,Row);
                if(page==Records && e.phase==LoanPhase::Ready)
                    btn(CANCEL_ROW+i,L"取消",right()-177,top+52+i*52,58,32,Plain);
            }
            std::vector<int> stale;
            for(auto& pair:buttons) if(pair.first>=ACTION) {
                bool cancel=pair.first>=CANCEL_ROW;
                int i=pair.first-(cancel?CANCEL_ROW:ACTION);
                if(i>=capacity||i+first>=n||!actionable(rows[first+i])||(cancel && rows[first+i].phase!=LoanPhase::Ready)) stale.push_back(pair.first);
            }
            for(int id:stale) remove(id);
            if(n==0 && page==Overview && !total) {
                btn(TODAY_SAMPLE,L"载入今日示例",left+span()/2-172,top+125,160,40,Primary);
                btn(SAMPLE,L"固定课堂示例",left+span()/2+12,top+125,160,40,Plain);
            }
            btn(PREV,L"上一页",right()-185,height-84,78,32);
            btn(NEXT,L"下一页",right()-97,height-84,78,32);
            EnableWindow(control(PREV),first>0);
            EnableWindow(control(NEXT),first+capacity<n);
        } else if(page==Edit) {
            const auto& e=*lab.inventory().find(selected);
            input(NAME,left+30,231,370,wide(e.name),L"器材名称");
            btn(SUBMIT,L"保存名称",left+30,302,148,44,Primary);
            btn(BACK,L"返回库存",left+193,302,132,44);
            int bx=left+462;
            if(e.status==EquipmentStatus::Normal)
                btn(REPAIR,L"送修",bx,302,108,44,Selected,0,paper);
            else
                btn(RESTORE,L"恢复正常",bx,302,108,44,Primary,0,paper);
            if(e.status!=EquipmentStatus::Retired)
                btn(RETIRE,L"停用",bx+119,302,108,44,Plain,0,paper);
        } else if(page==Archive) {
            archiveControls();
        } else {
            if(page==Register) {
                input(EQUIP_ID,left+30,180,410,L"",L"例如 S1");
                input(NAME,left+30,273,410,L"",L"例如 示波器");
            } else {
                timeInputs(left+30,207);
                if(!classroom) btn(NOW_SLOT,L"从现在起",left+322,167,104,32,Selected);
                input(PERSON,left+30,301,396,L"",L"填写虚构代号，例如 StudentA");
            }
            btn(SUBMIT,page==Register?L"确认新增":L"提交预约",left+30,404,152,44,Primary);
            btn(BACK,L"取消",left+198,404,104,44);
        }
        InvalidateRect(win,nullptr,FALSE);
    }
    void show(Page p,const wstring& note=L"",bool reset=true) {
        ready=false;
        for(auto c:controls) DestroyWindow(c.second);
        controls.clear();buttons.clear();hover=0;
        if(reset) {first=0;search.clear();onlyActive=false;onlyAvailable=false;}
        page=p;notice=note;failed=false;
        real=LocalMinute::now(&seconds);
        if(following && devices()) applied=real.window();
        rebuildRows();ready=true;layout();
        SetFocus(control(page==Welcome?GUEST:page==Edit?NAME:page==Register?EQUIP_ID:page==Borrow?PERSON:page==Archive?LOAD:SEARCH));
    }
    void status(const wstring& s,bool error=true) {
        failed=error;notice=s;InvalidateRect(win,nullptr,FALSE);
    }
    bool yes(const wstring& msg) {
        return MessageBoxW(win,msg.c_str(),L"LabDesk",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES;
    }
    void archiveControls(){
        using namespace archives;
        int x=left+26,r=right()-26;
        btn(SAVE,L"保存当前档",r-148,119,148,40,Primary,0xE74E);
        bool init=!control(SLOTS);
        HWND combo=make(SLOTS,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL,
                        x,217,span()-225,240);
        SendMessageW(combo,CB_SETITEMHEIGHT,-1,32);
        if(init) {
            slotNames=archives::list();
            int index=0;
            for(size_t i=0;i<slotNames.size();++i){
                const auto& s=slotNames[i];
                wstring desc=label(s);
                if(s.empty()&&!archives::exists(s)) desc+=L"（尚未保存）";
                SendMessageW(combo,CB_ADDSTRING,0,(LPARAM)desc.c_str());
                if(s==slotName) index=int(i);
            }
            SendMessageW(combo,CB_SETCURSEL,index,0);
        }
        btn(LOAD,L"读取存档",r-148,214,148,40,Selected,0xE8E5);
        input(SLOT_NAME,x,329,span()-355,L"",L"输入存档名，例如 物理实验室");
        btn(NEW_SLOT,L"新建空档",r-279,329,130,41,Plain,0xE710);
        btn(AS_SLOT,L"另存为",r-136,329,136,41,Selected,0xE792);
        btn(IMPORT_SLOT,L"一键导入示例",x,477,160,40,Primary);
        btn(TODAY_SAMPLE,L"载入今日示例",x+174,477,151,40,Selected);
        btn(SAMPLE,L"固定课堂示例",x+339,477,151,40);
    }
    void createSlot(bool blank) {
        wstring name=read(SLOT_NAME);
        if(!archives::valid(name)){
            status(L"请输入 1–20 个中文、字母、数字、短横线或下划线，可含内部空格。请勿使用默认存档。");
            return;
        }
        if(blank && dirty && !yes(L"新建空档会清空窗口中未保存的修改。要保留当前内容，请取消并选择「另存为」。继续吗？"))return;
        Lab empty;
        if(!archives::create(blank?empty:lab,name)){
            status(L"新建失败。请检查名称是否重复或程序文件夹是否可写。原存档未变。");
            return;
        }
        if(blank){
            lab=std::move(empty);
            classroom=false;following=true;
            real=LocalMinute::now(&seconds);applied=real.window();
        }
        dirty=false;slotName=name;
        show(Archive,L"已切换到「"+name+(blank?L"」。可直接新增器材或导入示例。":L"」。已保存当前数据，原档未改动。"));
    }
    bool save() {
        if(!admin) {status(L"请切换到管理员模式保存。");return false;}
        const wstring name=archives::label(slotName);
        if(archives::exists(slotName) &&
           !yes(L"用当前 "+to_wstring(total)+L" 台器材和全部借用记录替换「"+name+L"」？"))return false;
        if(!archives::save(lab,slotName)){status(L"保存失败。请检查存档目录是否存在、可写，或文件是否被占用。");return false;}
        dirty=false;
        const auto msg=L"已保存到「"+name+L"」  ·  lab_state.txt";
        if(page==Archive)show(Archive,msg);else status(msg,false);
        return true;
    }
    void restore(int id) {
        wstring target=slotName;
        if(id==LOAD){
            const auto i=SendMessageW(control(SLOTS),CB_GETCURSEL,0,0);
            if(i<0||size_t(i)>=slotNames.size()){status(L"请先选择要读取的存档。");return;}
            target=slotNames[size_t(i)];
            if(!archives::exists(target)){status(L"没有找到此存档。请先一键导入示例或新建空档。");return;}
        }
        if ((dirty || total) && !yes(L"载入后将替换窗口中的数据，未保存的修改会丢失。继续吗？")) return;
        real=LocalMinute::now(&seconds);
        bool ok=false;
        if(id==LOAD) ok=archives::load(lab,target);
        else if(id==IMPORT_SLOT) ok=archives::example(lab);
        else if(portable::start()&&portable::regular(L"sample.lab"))
            ok=id==TODAY_SAMPLE?lab.loadTodaySample("sample.lab",real):lab.load("sample.lab");
        if(!ok){
            status(id==LOAD?L"存档无效或无法读取。当前数据和保存位置均未改变。":
                   id==IMPORT_SLOT?L"请确认程序目录内有完整的 Example\\lab_state.txt。当前数据未变。":
                   L"无法读取 sample.lab，请检查演示文件。当前数据未变。");
            return;
        }
        slotName=target;
        dirty=id!=LOAD;
        lesson="10:00"; classroom=id==SAMPLE||id==IMPORT_SLOT;
        following=!classroom;
        applied=reference().window();
        if(classroom) show(Overview,L"课堂示例已载入。点击「回到现在」恢复本机时间。保存前可用「另存为」创建副本。");
        else if(id==TODAY_SAMPLE) show(Overview,L"已按本机时间生成两笔借用。");
        else show(Overview,L"已读取「"+archives::label(slotName)+L"」，按本机时间显示状态。");
    }
    void action(int id) {
        if(id!=CALENDAR) hideCalendar();
        if(page==Welcome) {
            if(id!=GUEST && id!=ADMIN) return;
            admin=id==ADMIN;
            show(Overview);
            return;
        }
        if(!admin && (id==MANAGE||id==FILES||id==SAVE||id==ADD||id==LOAD||
           id==REPAIR||id==RETIRE||id==RESTORE||page==Edit||page==Register)) return;
        if(id==ADVANCE && classroom && page==Records) {
            string next=reference().window(15).end;
            if(next=="24:00"){status(L"已到课堂当日末尾。");return;}
            lesson=next;
            show(Records,L"课堂时间已推进到 "+wide(lesson)+L"，未领取的超时预约已释放。",false);
            return;
        }
        if(id==SWITCH_MODE) show(Welcome);
        else if(id==MANAGE) show(Stock);
        else if(id==HOME) show(Overview);
        else if(id==HISTORY) show(Records);
        else if(id==FILES) show(Archive);
        else if(id==ADD) show(Register);
        else if(id==SAVE) save();
        else if(page==Archive && admin && (id==NEW_SLOT||id==AS_SLOT))createSlot(id==NEW_SLOT);
        else if(page==Archive && admin && id==IMPORT_SLOT)restore(id);
        else if(id==LOAD || id==SAMPLE || id==TODAY_SAMPLE) restore(id);
        else if(id==NOW_SLOT) {
            real=LocalMinute::now(&seconds);
            if(page==Borrow) {
                fillTime(real.window());
                status(L"已填入当前时段，请确认后提交。",false);
                return;
            }
            classroom=false; following=true;first=0;search=read(SEARCH);
            show(page,L"从现在起查一小时，每分钟更新，最晚到当天 24:00。",false);
        }
        else if(id==BACK) show(page==Edit?Stock:Overview,L"",false);
        else if(id==CALENDAR) calendar();
        else if(id==APPLY||id==FILTER||id==AVAILABLE) {
            if(devices()) {
                Slot s=current();
                if(!s.valid()) {status(L"查询未生效。请检查日期及起止时间，结束必须晚于开始。");return;}
                if(!same(s,applied)) following=false;
                applied=s;
            }
            search=read(SEARCH);first=0;
            if(id==FILTER) onlyActive=!onlyActive;
            if(id==AVAILABLE) onlyAvailable=!onlyAvailable;
            show(page,L"已更新结果",false);
        } else if(id==PREV||id==NEXT) {
            first+=id==NEXT?capacity:-capacity;
            layout();
        } else if(page==Edit && id==SUBMIT) {
            if(!lab.rename(selected,utf8(read(NAME)))) {
                status(L"名称无效。请输入 1 至 80 字节的名称，不能含竖线或全为空格。");return;
            }
            dirty=true;show(Stock,L"名称已更新  "+wide(selected));
        } else if(page==Edit && (id==REPAIR||id==RETIRE||id==RESTORE)) {
            const Equipment* e=lab.inventory().find(selected);
            if(read(NAME)!=wide(e->name)) {status(L"请先保存新名称，或还原输入后再修改状态。");return;}
            EquipmentStatus next=id==REPAIR?EquipmentStatus::Maintenance:
                                 id==RETIRE?EquipmentStatus::Retired:EquipmentStatus::Normal;
            if(id==RETIRE && !yes(L"停用 "+wide(selected)+L"？将保留历史记录，之后可恢复。")) return;
            if(!lab.setStatus(selected,next)) {
                status(L"无法修改。请先归还该器材的全部活动借用，包括其他日期的预约。");return;
            }
            dirty=true;
            show(Stock,wide(selected)+(id==REPAIR?L" 已送修":id==RETIRE?L" 已停用，历史记录已保留":L" 已恢复正常"));
        } else if(id==SUBMIT && page==Register) {
            string code=utf8(read(EQUIP_ID));
            if(!lab.add(code,utf8(read(NAME)))) {status(L"新增失败。请检查编号是否重复、字段是否为空、过长或含竖线。");return;}
            dirty=true;
            show(Overview,L"已新增器材  "+wide(code));
        } else if(id==SUBMIT && page==Borrow) {
            Slot s=current();
            real=LocalMinute::now(&seconds);
            const LocalMinute clock=reference();
            BorrowResult result=lab.reserve(selected,utf8(read(PERSON)),s,&clock);
            if(result==BorrowResult::Past) {status(L"开始时间已过，请重新选择当前或未来时段。");return;}
            if(result==BorrowResult::Overdue) {status(L"该器材已逾期，请先在借还记录中归还。");return;}
            if(result==BorrowResult::Overlap) {status(L"该设备在所选时段已有借用。请选择其他时间。");return;}
            if(result!=BorrowResult::Accepted) {status(L"借用失败。请检查借用者、日期和起止时间。");return;}
            if(!same(s,applied)) following=false;
            dirty=true;applied=s;
            show(Overview,wstring(L"预约成功，请到借还记录领取  ·  ")+wide(selected)+L"    借用编号 #"+to_wstring(lab.loans().records().size()));
        } else if(id>=ACTION && list() && first+id-(id>=CANCEL_ROW?CANCEL_ROW:ACTION)<int(rows.size())) {
            Entry e=rows[first+id-(id>=CANCEL_ROW?CANCEL_ROW:ACTION)];
            if(devices()) {
                if(!actionable(e)) return;
                selected=e.id;
                show(page==Stock?Edit:Borrow,L"",false);
            } else {
                char op=id>=CANCEL_ROW || e.phase==LoanPhase::Scheduled?'C':e.phase==LoanPhase::Ready?'P':'R';
                wstring verb=op=='P'?L"领取":op=='C'?L"取消预约":e.phase==LoanPhase::Ongoing?L"提前归还":L"归还";
                if(!yes(L"确认"+verb+L" #"+to_wstring(e.number)+L"  "+wide(e.id)+L"？")) return;
                real=LocalMinute::now(&seconds);
                if(lab.expire(reference())) dirty=true;
                if(!lab.act(e.number,op,reference())) {
                    show(Records,L"操作未完成。请检查领取时间和该器材的逾期记录。",false);return;
                }
                dirty=true;show(Records,L"已"+verb+L" #"+to_wstring(e.number)+L"  ·  "+wide(e.id),false);
            }
        }
    }
    void drawButton(DRAWITEMSTRUCT& d) {
        int id=d.CtlID;
        if(!buttons.count(id)) return;
        Button b=buttons[id];
        Canvas a{d.hDC,fonts};
        int w=d.rcItem.right,h=d.rcItem.bottom;
        bool hot=hover==id, down=d.itemState&ODS_SELECTED,disabled=d.itemState&ODS_DISABLED;
        COLORREF fg=ink,bg=white,stroke=edge;
        a.rect(0,0,w,h,b.bg);
        if(b.style==Sidebar) {
            bool on=(id==HOME&&(page==Overview||page==Register||page==Borrow))||
                    (id==MANAGE&&(page==Stock||page==Edit))||
                    (id==HISTORY&&page==Records)||(id==FILES&&page==Archive);
            a.rect(0,0,w,h,on?slate:hot?RGB(24,51,71):navy,9);
            if(on) a.rect(0,12,3,22,mint);
            a.icon(16,12,18,b.icon,on?mint:RGB(185,205,218));
            a.text(51,0,w-60,h,value(d.hwndItem),15,on?white:RGB(202,218,231),on);
        } else {
            if(b.style==Primary) {bg=hot?RGB(0,102,95):teal;fg=white;stroke=bg;}
            else if(b.style==Selected||b.style==Row) {
                bg=hot?RGB(197,238,228):soft;fg=teal;stroke=bg;
            } else if(hot) {bg=ice;stroke=blue;}
            if(disabled) {bg=paper;fg=RGB(160,175,184);stroke=edge;}
            a.rect(0,0,w,h,down?slate:bg,7,stroke);
            if(b.icon) a.icon(page==Welcome?95:14,h/2-10,17,b.icon,down?white:fg);
            a.text(b.icon?22:0,0,w-(b.icon?22:0),h,value(d.hwndItem),page==Welcome?18:h<34?14:15,down?white:fg,
                   b.style==Primary,DT_CENTER);
        }
        if((d.itemState&ODS_FOCUS)&&!(d.itemState&ODS_NOFOCUSRECT)){
            RECT r=d.rcItem;InflateRect(&r,-4,-4);DrawFocusRect(d.hDC,&r);
        }
    }
    void fieldBox(Canvas& a,int x,int y,int w) {
        a.rect(x,y,w,41,white,7,edge);
    }
    void timeBoxes(Canvas& a,int x,int y) {
        fieldBox(a,x,y,142);fieldBox(a,x+196,y,84);fieldBox(a,x+312,y,84);
        a.text(x+280,y,32,41,L"至",14,muted,false,DT_CENTER);
    }
    void welcome(Canvas& a) {
        int mid=width/2, y=height/2;
        a.rect(0,0,width,height,white);
        a.rect(0,0,mid,height,navy);
        a.logo(56,52);
        a.text(112,51,230,46,L"LabDesk",29,white,true,DT_LEFT,1);
        a.text(56,y-157,mid-70,66,L"实验室器材借用系统",40,white,true);
        a.text(58,y-83,mid-80,36,L"查询空闲时段，安排下一场实验。",19,RGB(173,207,220));
        // Scope trace echoes the oscilloscope in the classroom demo.
        {
            using namespace Gdiplus;
            Graphics g(a.dc);
            g.SetSmoothingMode(SmoothingModeAntiAlias);
            Pen grid(Color(29,58,79)), wave(Color(100,231,201),3.0f);
            for(int x=0;x<mid;x+=32) g.DrawLine(&grid,x,y+10,x,y+202);
            for(int i=0;i<=6;++i) g.DrawLine(&grid,0,y+10+i*32,mid,y+10+i*32);
            PointF p[10]={{0,0},{.15f,0},{.21f,-24},{.29f,58},{.4f,-72},
                          {.48f,0},{.63f,0},{.7f,-24},{.78f,0},{1,0}};
            for(auto& pt:p){pt.X*=mid;pt.Y+=y+106;}
            wave.SetLineJoin(LineJoinRound);
            g.DrawLines(&wave,p,10);
        }
        a.text(57,height-72,mid-60,28,L"本机时间     "+wide(real.date)+L"     "+timeLabel(),16,mint,true);
        int x=mid+64;
        a.text(x,y-192,360,56,L"选择使用模式",32,ink,true);
        a.text(x,y-135,370,35,total?L"切换身份会保留当前器材和借还记录。":L"首次体验可在器材总览载入今日示例。",16,muted);
        a.text(x,y-1,342,36,L"查询时段、借用和归还器材",15,muted,false,DT_CENTER);
        a.text(x,y+114,342,36,L"管理库存、维修状态和本地存档",15,muted,false,DT_CENTER);
        a.text(x,y+195,342,30,L"单机演示模式，无需账号或密码",14,teal,false,DT_CENTER);
    }
    void stats(Canvas& a) {
        const size_t values[]={counts.inStock(),counts.available,counts.occupied,
                               counts.maintenance,counts.retired};
        const wchar_t* names[]={L"在库总数",L"时段可借",L"时段冲突或逾期",L"维修中",L"已停用"};
        const wchar_t icons[]={0xECA5,0xE73E,0xE823,0xE90F,0xE769};
        COLORREF fg[]={blue,teal,red,RGB(157,93,9),muted};
        int cols=page==Stock?5:4;
        int step=(span()+12)/cols;
        for(int i=0;i<cols;++i) {
            int x=left+step*i,w=i==cols-1?right()-x:step-12;
            bool accent=i==1;
            a.rect(x,91,w,94,accent?teal:white,12,accent?teal:edge);
            a.icon(x+w-39,107,19,icons[i],accent?mint:fg[i]);
            a.text(x+16,100,w-49,28,names[i],14,accent?white:muted);
            a.text(x+15,125,w-20,48,to_wstring(values[i]),33,accent?white:fg[i],true,DT_LEFT,1);
        }
    }
    void paintEdit(Canvas& a) {
        const auto& e=*lab.inventory().find(selected);
        int x=left+30,bx=left+462,w=span()-490;
        a.rect(left,98,span(),378,white,14,edge);
        a.text(x,119,385,49,wide(selected),26,teal,true);
        a.text(x,190,382,30,L"器材名称",15,ink,true);
        fieldBox(a,x,231,370);
        a.text(x,367,380,32,L"器材编号固定，修改名称会保留已有借用记录。",14,muted);
        a.rect(bx-18,128,w+18,280,paper,12);
        a.text(bx,146,w,32,L"当前状态",15,muted);
        a.text(bx,184,w,41,e.status==EquipmentStatus::Retired?L"已停用":
            e.status==EquipmentStatus::Maintenance?L"维修中":L"正常",23,ink,true);
        bool activeLoan=lab.loans().hasActive(selected);
        a.text(bx,235,w,29,activeLoan?L"有未归还的借用或预约":L"暂无未归还的借用",15,activeLoan?red:teal,true);
        a.text(bx,359,w,30,L"停用后仍可查历史、恢复使用。",14,muted);
    }
    void paintList(Canvas& a) {
        bool inv=devices();
        if(inv) {
            stats(a);
            a.rect(left,195,span(),72,white,11,edge);
            timeBoxes(a,left+16,210);
            fieldBox(a,left+444,210,span()-562);
            a.icon(left+454,220,17,0xE721,muted);
        } else {
            a.rect(left,86,span(),72,white,11,edge);
            fieldBox(a,left+154,102,span()-272);
            a.icon(left+164,112,17,0xE721,muted);
        }
        int top=tableTop(),n=int(rows.size()),x=left+21,r=right();
        a.rect(left,top,span(),height-top-40,white,12,edge);
        a.rect(left+1,top+1,span()-2,42,RGB(233,240,245),10);
        a.rect(left+1,top+30,span()-2,13,RGB(233,240,245));
        auto heading=[&](int pos,const wchar_t* t){a.text(pos,top,125,42,t,14,muted,true);};
        heading(x,inv?L"器材编号":L"借用号");
        if(inv) {heading(x+150,L"器材名称");heading(r-338,L"当前状态");}
        else {heading(x+76,L"器材");heading(x+173,L"借用者");heading(r-510,L"借用日期与时间");}
        heading(inv?r-231:r-265,inv?L"所选时段":L"记录状态");
        heading(r-82,L"操作");
        for(int i=0;i<capacity&&first+i<n;i++){
            const auto& row=rows[first+i];
            int y=top+42+i*52;
            if(inv) {
                a.text(x,y,138,52,wide(row.id),16,ink,true);
                a.text(x+150,y,r-500-x,52,row.name,15);
                const bool out=row.state!=EquipmentStatus::Normal;
                const bool lateNow=row.phase==LoanPhase::Overdue;
                const bool inUse=row.phase==LoanPhase::Ongoing;
                a.text(r-338,y,94,52,out?(row.state==EquipmentStatus::Maintenance?L"维修中":L"已停用"):
                    lateNow?L"已逾期":inUse?L"借用中":L"空闲",14,
                    out?muted:lateNow?red:inUse?RGB(151,88,4):teal,true);
            } else {
                a.text(x,y,72,52,L"#"+to_wstring(row.number),16,teal,true);
                a.text(x+76,y,90,52,wide(row.id));
                a.text(x+173,y,r-694-x,52,row.name);
                a.text(r-510,y,237,52,row.detail,14);
            }
            if(!inv) r-=34;
            bool readyNow=row.phase==LoanPhase::Ready && (!inv || row.flag);
            COLORREF c=row.flag?red:teal;
            bool repair=inv && row.state==EquipmentStatus::Maintenance;
            bool retired=inv && row.state==EquipmentStatus::Retired;
            bool late=row.phase==LoanPhase::Overdue;
            bool scheduled=row.phase==LoanPhase::Scheduled && (!inv || row.flag);
            bool ongoing=!inv && row.phase==LoanPhase::Ongoing;
            if(scheduled||readyNow) c=blue;
            if(row.phase==LoanPhase::Cancelled||row.phase==LoanPhase::Expired) c=muted;
            if(ongoing) c=RGB(151,88,4);
            if(late) c=red;
            if(repair) c=RGB(151,88,4);
            if(retired) c=muted;
            a.rect(r-238,y+12,80,28,(scheduled||readyNow)?ice:(repair||ongoing)?RGB(255,243,215):
                   retired?paper:(late||row.flag)?rose:soft,13);
            a.rect(r-227,y+23,6,6,c,3);
            a.text(r-219,y+2,60,48,readyNow?L"待领取":row.phase==LoanPhase::Cancelled?L"已取消":
                   row.phase==LoanPhase::Expired?L"已释放":row.phase==LoanPhase::Early?L"提前归还":late?L"已逾期":scheduled?L"已预约":ongoing?L"借用中":
                   repair?L"维修中":retired?L"已停用":inv?(row.flag?L"冲突":L"可借"):L"已归还",row.phase==LoanPhase::Early?12:13,c,true,DT_CENTER);
            if(!inv) r+=34;
            if((repair||late) && page==Overview) a.text(r-110,y,90,52,L"暂停借用",14,muted,false,DT_CENTER);
            if(!inv&&!row.flag) a.text(r-110,y,90,52,L"—",14,muted,false,DT_CENTER);
            a.rect(x,y+51,span()-42,1,edge);
        }
        if(!n) {
            wstring t=!search.empty()?L"未找到匹配项，请清空搜索框再查询":
                inv?(total?L"暂无符合条件的器材，请调整时段或筛选条件":L"暂无器材。选择今日示例，或按原讲稿演示固定日期。"):L"暂无相关借用记录";
            a.text(x,top+74,span()-42,44,t,16,muted,false,DT_CENTER);
        }
        a.text(x,height-85,span()-230,34,L"共 "+to_wstring(n)+L" 项     第 "+to_wstring(first/capacity+1)+
               L" / "+to_wstring(std::max(1,(n+capacity-1)/capacity))+L" 页",13,muted);
    }
    void paintForm(Canvas& a) {
        int x=left+30;
        a.rect(left,98,span(),408,white,14,edge);
        if(page==Register) {
            a.text(x,143,300,30,L"器材编号",15,ink,true);
            fieldBox(a,x,180,410);
            a.text(x,236,300,30,L"器材名称",15,ink,true);fieldBox(a,x,273,410);
            a.text(x,337,435,30,L"每台实物使用唯一编号。名称可重复，每项最多 80 字节。",14,muted);
            a.rect(x+458,143,span()-518,203,paper,12);
            a.text(x+480,162,180,32,L"登记示例",16,ink,true);
            a.text(x+480,210,183,30,L"S1     数字示波器",15,teal,true);
            a.text(x+480,246,183,30,L"S2     数字示波器",15,teal,true);
            a.text(x+480,294,184,30,L"同型号的器材可分别借用。",13,muted);
        } else {
            auto e=lab.inventory().find(selected);
            a.text(x,118,span()-60,38,wide(selected+"     "+(e?e->name:"")),22,teal,true);
            a.text(x,170,400,30,L"借用日期与时段",15,ink,true);
            timeBoxes(a,x,207);
            a.text(x,265,300,30,L"借用者",15,ink,true);fieldBox(a,x,301,396);
            a.text(x,356,425,28,L"提交后请到借还记录领取。开始后保留 15 分钟。",14,muted);
            int bx=x+434,bw=span()-494;
            a.rect(bx,174,bw,207,paper,12);
            a.text(bx+18,188,bw-36,28,L"这台器材的活动记录",15,ink,true);
            int count=0;
            for(const auto& l:lab.loans().records()) {
                if(l.equipment!=selected || !l.active) continue;
                if(count<3) a.text(bx+18,226+34*count,bw-36,29,
                    wide(l.slot.date+"    "+l.slot.start+" - "+l.slot.end),14,red);
                ++count;
            }
            if(!count) a.text(bx+18,229,bw-36,28,L"暂无未归还记录",15,teal);
            a.text(bx+18,340,bw-36,25,count>3?L"其余记录请在借还记录中查看":L"可从上一笔的结束时刻开始借用",13,muted);
        }
    }
    void paintFiles(Canvas& a) {
        int x=left+26,w=span()-52;
        a.rect(left,95,span(),176,white,14,edge);
        a.text(x,107,w-170,35,L"当前存档   "+archives::label(slotName),19,ink,true);
        a.text(x,143,w-164,24,L"窗口内 "+to_wstring(total)+L" 台器材  /  "+to_wstring(active)+
            L" 笔活动记录     "+(dirty?L"尚未保存":L"选择下方存档后点「读取存档」切换"),14,muted);
        a.text(x,179,w,26,L"本机存档列表",15,ink,true);
        a.rect(left,286,span(),129,white,14,edge);
        a.text(x,294,w,30,L"新建存档",17,ink,true);
        fieldBox(a,x,329,span()-355);
        a.text(x,378,w,25,L"新建空档从零开始，另存为会复制窗口中的数据。两种方式都会切换到新档。",14,muted);
        a.rect(left,430,span(),105,white,14,edge);
        a.text(x,437,w,33,L"随包示例     导入固定课堂数据，保留示例原件",16,ink,true);
    }
    void paint(HDC dc) {
        Canvas a{dc,fonts};
        if(page==Welcome) {welcome(a);return;}
        a.rect(0,0,width,height,paper);a.rect(0,0,side,height,navy);
        a.logo(21,30);
        a.text(74,26,115,33,L"LabDesk",23,white,true,DT_LEFT,1);
        a.text(75,57,113,21,admin?L"管理员模式":L"普通用户",13,mint);
        a.rect(21,102,150,1,slate);
        a.rect(16,height-257,160,69,slate,10);
        a.text(28,height-252,140,25,L"本机   "+wide(real.date),13,RGB(186,210,220));
        a.text(28,height-229,140,36,timeLabel(),25,mint,true,DT_LEFT,1);
        a.rect(21,height-119,150,1,slate);
        a.rect(23,height-91,8,8,dirty?RGB(255,185,105):mint,4);
        a.text(41,height-105,136,35,dirty?L"有未保存的修改":L"本地离线模式",14,white);
        a.text(22,height-72,160,26,L"活动 "+to_wstring(active)+L"    逾期 "+to_wstring(overdue),14,
               overdue?RGB(255,190,131):RGB(176,204,216));
        a.text(22,height-44,164,25,classroom?L"课堂  2027-01-10 "+wide(lesson):L"本机时间模式",13,classroom?RGB(255,190,131):mint);
        a.text(left,17,span()-385,39,titles[page],26,ink,true);
        wstring subtitle=devices()?(classroom?L"课堂   ":following?L"实时   ":L"指定   ")+wide(applied.date+"   "+applied.start+"–"+applied.end):
            page==Edit?L"修改名称或更新器材状态":
            page==Records?L"开始后 15 分钟内领取，最迟在结束前。未领取自动释放。":page==Archive?L"仅使用程序所在文件夹   /   每份存档均为 lab_state.txt":
            page==Borrow?L"确认设备与时间后，填写借用人代号":L"为每台器材登记独立编号";
        a.text(left+1,56,devices()&&admin?span()-520:span()-245,23,subtitle,devices()?13:14,muted);
        if(page==Archive)a.text(right()-240,22,238,44,L"当前设备  /  本地离线",14,teal,true,DT_RIGHT);
        if(list()) paintList(a);
        else if(page==Archive) paintFiles(a);
        else if(page==Edit) paintEdit(a);
        else paintForm(a);
        if(failed && (page==Edit||page==Register||page==Borrow)) {
            a.rect(left,514,span(),44,rose,9);
            a.text(left+15,515,span()-30,42,notice,14,red,true);
            return;
        }
        a.text(left,height-39,span(),38,notice.empty()?(admin?L"退出前请保存。重新启动后在「本地存档」中读取。":L"可通过「切换身份」进入管理员模式，读取或保存本地数据。"):notice,
            14,failed?red:notice.empty()?muted:teal,!notice.empty());
    }
public:
    void init(HWND h) {
        win=h;
        real=LocalMinute::now(&seconds);
        applied=real.window();
        SetTimer(win,1,1000,nullptr);
        RECT r;GetClientRect(win,&r);width=r.right;height=r.bottom;
        show(Welcome);
    }
    void track(HWND c) {
        int id=c?GetDlgCtrlID(c):0;
        if(!buttons.count(id)) id=0;
        if(hover==id) return;
        if(control(hover)) InvalidateRect(control(hover),nullptr,FALSE);
        hover=id;
        if(id) InvalidateRect(c,nullptr,FALSE);
    }
    bool key(MSG& m) {
        if(m.message!=WM_KEYDOWN) return false;
        if(m.wParam==VK_ESCAPE) {
            if(control(MONTH)) hideCalendar();
            else if(page==Borrow||page==Register||page==Edit) action(BACK);
            return true;
        }
        if(m.wParam==VK_RETURN && m.hwnd!=control(MONTH)) {
            int id=GetDlgCtrlID(m.hwnd);
            if(page==Archive && (id==SLOTS||id==SLOT_NAME)) {
                if(id==SLOTS) action(LOAD);
                else status(L"请选择「新建空档」或「另存为」。",false);
                return true;
            }
            if(buttons.count(id)) SendMessageW(m.hwnd,BM_CLICK,0,0);
            else if(page!=Archive) action(list()?APPLY:SUBMIT);
            return true;
        }
        if(m.wParam=='S'&&(GetKeyState(VK_CONTROL)&0x8000)) {if(page!=Welcome) save();return true;}
        return false;
    }
    LRESULT handle(HWND h,UINT msg,WPARAM wp,LPARAM lp) {
        switch(msg) {
        case WM_CREATE:init(h);return 0;
        case WM_TIMER:if(wp==1) refreshClock();return 0;
        case WM_TIMECHANGE:refreshClock();return 0;
        case WM_GETMINMAXINFO:{
            RECT r={0,0,988,602};AdjustWindowRect(&r,WS_OVERLAPPEDWINDOW,FALSE);
            ((MINMAXINFO*)lp)->ptMinTrackSize={r.right-r.left,r.bottom-r.top};return 0;}
        case WM_SIZE:if(wp!=SIZE_MINIMIZED){width=LOWORD(lp);height=HIWORD(lp);layout();}return 0;
        case WM_ERASEBKGND:return 1;
        case WM_DRAWITEM:drawButton(*(DRAWITEMSTRUCT*)lp);return TRUE;
        case WM_CTLCOLOREDIT:
            SetTextColor((HDC)wp,ink);SetBkColor((HDC)wp,white);return (LRESULT)GetStockObject(WHITE_BRUSH);
        case WM_LBUTTONDOWN:hideCalendar();return 0;
        case WM_NOTIFY:
            if(((NMHDR*)lp)->idFrom==MONTH && ((NMHDR*)lp)->code==MCN_SELECT) {
                SetWindowTextW(control(WHEN),dateText(((NMSELCHANGE*)lp)->stSelStart).c_str());
                PostMessageW(h,WM_APP,0,0);
            }return 0;
        case WM_APP: hideCalendar();SetFocus(control(START));return 0;
        case WM_COMMAND:
            if(ready && !editingTime && devices() && following &&
               HIWORD(wp)==EN_CHANGE && LOWORD(wp)>=WHEN && LOWORD(wp)<=END_TIME &&
               control(END_TIME) && !same(current(),applied)) {
                following=false;
                if(control(NOW_SLOT)) btn(NOW_SLOT,L"回到现在",admin?right()-511:right()-263,
                                          27,119,40,Plain,0xE823,paper);
                status(L"正在编辑时段。点「查询」生效，点「回到现在」恢复实时跟随。",false);
            }
            if(ready && HIWORD(wp)==BN_CLICKED && buttons.count(LOWORD(wp))) action(LOWORD(wp));
            return 0;
        case WM_PAINT:{
            PAINTSTRUCT ps;
            HDC out=BeginPaint(h,&ps),mem=CreateCompatibleDC(out);
            HBITMAP buf=CreateCompatibleBitmap(out,width,height);
            auto old=SelectObject(mem,buf);
            paint(mem);BitBlt(out,0,0,width,height,mem,0,0,SRCCOPY);
            SelectObject(mem,old);DeleteObject(buf);DeleteDC(mem);EndPaint(h,&ps);return 0;}
        case WM_PRINTCLIENT:paint((HDC)wp);return 0;
        case WM_CLOSE:
            if(dirty && (!admin || page==Welcome)) {
                if(!yes(L"数据尚未保存。确认放弃本次修改并退出？选择“否”可切换到管理员模式保存。")) return 0;
            } else if(dirty) {
                int answer=MessageBoxW(h,L"有未保存的修改。退出前保存吗？",L"LabDesk",MB_YESNOCANCEL|MB_ICONQUESTION);
                if(answer==IDCANCEL || (answer==IDYES&&!save())) return 0;
            }
            DestroyWindow(h);return 0;
        case WM_DESTROY:KillTimer(h,1);PostQuitMessage(0);return 0;
        }
        return DefWindowProcW(h,msg,wp,lp);
    }
};
Desktop app;
LRESULT CALLBACK windowProc(HWND h,UINT m,WPARAM w,LPARAM l){return app.handle(h,m,w,l);}
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR,int show) {
    if(!portable::start()){
        MessageBoxW(nullptr,L"无法定位程序文件夹，请将完整文件夹解压到本地后再启动。",L"LabDesk",MB_ICONERROR);
        return 1;
    }
    Gdiplus::GdiplusStartupInput opts;
    ULONG_PTR token;
    if(Gdiplus::GdiplusStartup(&token,&opts,nullptr)!=Gdiplus::Ok) return 1;
    // A separate activation context enables v6 controls without replacing
    // the executable manifest supplied by the MinGW linker.
    wchar_t module[MAX_PATH]={};
    GetModuleFileNameW(nullptr,module,MAX_PATH);
    ACTCTXW descriptor={};
    descriptor.cbSize=sizeof(descriptor);
    descriptor.dwFlags=ACTCTX_FLAG_RESOURCE_NAME_VALID;
    descriptor.lpSource=module;
    descriptor.lpResourceName=MAKEINTRESOURCEW(2);
    HANDLE context=CreateActCtxW(&descriptor);
    ULONG_PTR cookie=0;
    if(context!=INVALID_HANDLE_VALUE) ActivateActCtx(context,&cookie);
    INITCOMMONCONTROLSEX common={sizeof(common),ICC_DATE_CLASSES|ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&common);
    WNDCLASSW wc={};
    wc.hInstance=instance;wc.lpfnWndProc=windowProc;wc.lpszClassName=L"LabDeskWindow";
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(1));
    if(!RegisterClassW(&wc)) return 1;
    RECT work={};SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
    int w=std::min<int>(1190,work.right-work.left-20),h=std::min<int>(835,work.bottom-work.top-20);
    HWND win=CreateWindowW(wc.lpszClassName,L"LabDesk  |  实验室器材借用系统",
        WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,(work.left+work.right-w)/2,(work.top+work.bottom-h)/2,
        w,h,nullptr,nullptr,instance,nullptr);
    if(!win) return 1;
    ShowWindow(win,show);UpdateWindow(win);
    MSG m;
    while(GetMessageW(&m,nullptr,0,0)>0) {
        if(m.message==WM_MOUSEMOVE) app.track(m.hwnd);
        if(app.key(m)||IsDialogMessageW(win,&m)) continue;
        TranslateMessage(&m);DispatchMessageW(&m);
    }
    if(cookie) DeactivateActCtx(0,cookie);
    if(context!=INVALID_HANDLE_VALUE) ReleaseActCtx(context);
    Gdiplus::GdiplusShutdown(token);
    return 0;
}
