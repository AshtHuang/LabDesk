#ifndef LAB_ARCHIVES_H
#define LAB_ARCHIVES_H
#include "lab.h"
#include "portable.h"
#include <algorithm>

namespace archives {
using std::wstring;
const wchar_t prefix[]=L"Save_";
inline wstring label(const wstring& name){return name.empty()?L"默认存档":name;}
inline bool valid(const wstring& name) {
    if(name.empty()||name.size()>20||name==L"默认存档"||name.front()==L' '||name.back()==L' ') return false;
    for(wchar_t c:name) {
        if((c>=L'0'&&c<=L'9')||(c>=L'A'&&c<=L'Z')||(c>=L'a'&&c<=L'z')||
           (c>=0x3400&&c<=0x9fff)||c==L'_'||c==L'-'||c==L' ') continue;
        return false;
    }
    return true;
}
inline wstring subdir(const wstring& name){return name.empty()?L"":prefix+name;}
inline std::vector<wstring> list(){
    std::vector<wstring> names(1);
    WIN32_FIND_DATAW data={};
    HANDLE search=FindFirstFileW(L"Save_*",&data);
    if(search==INVALID_HANDLE_VALUE) return names;
    do {
        const wstring dir=data.cFileName, name=dir.substr(5);
        if(valid(name)&&portable::folder(dir)&&portable::regular(dir+L"\\lab_state.txt"))
            names.push_back(name);
    }while(FindNextFileW(search,&data));
    FindClose(search);
    std::sort(names.begin()+1,names.end());
    return names;
}
// This single-threaded app uses the wide Win32 directory API to support Chinese
// names while the unchanged C++11 storage layer only receives ASCII basenames.
class ScopedSlot {
    wstring root;
public:
    bool entered=false;
    explicit ScopedSlot(const wstring& name):root(portable::directory()){
        if(root.empty()) return;
        const auto path=root+subdir(name);
        if(name.empty()||(valid(name)&&portable::folder(path)))
            entered=SetCurrentDirectoryW(path.c_str())!=FALSE;
    }
    ~ScopedSlot(){if(entered) SetCurrentDirectoryW(root.c_str());}
};
inline bool load(Lab& lab,const wstring& name){
    ScopedSlot slot(name);
    return slot.entered && portable::regular(L"lab_state.txt") && lab.load("lab_state.txt");
}
inline bool save(const Lab& lab,const wstring& name){
    ScopedSlot slot(name);
    return slot.entered && portable::writableSlot() && lab.save("lab_state.txt");
}
inline bool exists(const wstring& name){
    ScopedSlot slot(name);
    return slot.entered && GetFileAttributesW(L"lab_state.txt")!=INVALID_FILE_ATTRIBUTES;
}
inline bool create(const Lab& source,const wstring& name){
    if(!valid(name)||!portable::start()) return false;
    const auto dir=subdir(name);
    if(!CreateDirectoryW(dir.c_str(),nullptr)) return false;
    if(save(source,name)) return true;
    RemoveDirectoryW(dir.c_str()); // only the empty directory made by this call
    return false;
}
inline bool example(Lab& lab){
    return portable::start() && portable::folder(L"Example") &&
           portable::regular(L"Example\\lab_state.txt") && lab.load("Example\\lab_state.txt");
}
}
#endif
