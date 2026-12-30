#ifndef LAB_PORTABLE_H
#define LAB_PORTABLE_H

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include <vector>

// The UI never accepts paths. The CLI always uses the default slot beside its exe.
namespace portable {
inline std::wstring directory() {
    std::vector<wchar_t> buffer(32768);
    DWORD n=GetModuleFileNameW(nullptr,buffer.data(),DWORD(buffer.size()));
    if(!n || n>=buffer.size()) return L"";
    std::wstring path(buffer.data(),n);
    const auto sep=path.find_last_of(L"\\/");
    return sep==std::wstring::npos ? L"" : path.substr(0,sep+1);
}
inline bool start() {
    const auto root=directory();
    return !root.empty() && SetCurrentDirectoryW(root.c_str());
}
inline bool folder(const std::wstring& path) {
    const DWORD a=GetFileAttributesW(path.c_str());
    return a!=INVALID_FILE_ATTRIBUTES && (a&FILE_ATTRIBUTE_DIRECTORY) &&
           !(a&FILE_ATTRIBUTE_REPARSE_POINT);
}
// Do not follow links for the save, the input sample or the temporary file.
inline bool regular(const std::wstring& path,bool missingOK=false) {
    const DWORD a=GetFileAttributesW(path.c_str());
    if(a==INVALID_FILE_ATTRIBUTES) return missingOK && GetLastError()==ERROR_FILE_NOT_FOUND;
    if(a&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DEVICE)) return false;
    HANDLE f=CreateFileW(path.c_str(),FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(f==INVALID_HANDLE_VALUE) return false;
    BY_HANDLE_FILE_INFORMATION info={};
    bool ok=GetFileInformationByHandle(f,&info) && info.nNumberOfLinks==1 &&
            !(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT);
    CloseHandle(f);
    return ok;
}
inline bool writableSlot() {
    return regular(L"lab_state.txt",true) && regular(L"lab_state.txt.tmp",true);
}
}
#endif
#endif
