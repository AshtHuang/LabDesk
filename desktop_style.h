#ifndef LAB_DESKTOP_STYLE_H
#define LAB_DESKTOP_STYLE_H
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commctrl.h>
#include <gdiplus.h>
#include <algorithm>
#include <map>
#include <string>

namespace ui {
using std::wstring;
using std::string;
const COLORREF navy=RGB(15,37,57), slate=RGB(30,61,80), mint=RGB(100,231,201),
    ink=RGB(21,46,67), muted=RGB(85,108,129), paper=RGB(243,247,250),
    white=RGB(255,255,255), edge=RGB(218,228,236), teal=RGB(0,119,108),
    soft=RGB(224,247,240), red=RGB(176,64,46), rose=RGB(255,236,230),
    blue=RGB(51,100,186), ice=RGB(232,240,255);
inline wstring wide(const string& s) {
    int n=MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,nullptr,0);
    if (!n) return L"";
    wstring v(n,0);
    MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,&v[0],n);
    v.pop_back();
    return v;
}
inline string utf8(const wstring& s) {
    int n=WideCharToMultiByte(CP_UTF8,0,s.c_str(),-1,nullptr,0,nullptr,nullptr);
    if (!n) return "";
    string v(n,0);
    WideCharToMultiByte(CP_UTF8,0,s.c_str(),-1,&v[0],n,nullptr,nullptr);
    v.pop_back();
    return v;
}
inline wstring value(HWND h) {
    wstring s(GetWindowTextLengthW(h)+1,0);
    int n=GetWindowTextW(h,&s[0],static_cast<int>(s.size()));
    s.resize(n);
    return s;
}
struct Fonts {
    std::map<int,HFONT> pool;
    HFONT get(int size,bool bold=false,int family=0) {
        int k=size+100*bold+200*family;
        if (!pool.count(k)) pool[k]=CreateFontW(-size,0,0,0,bold?FW_BOLD:FW_NORMAL,
            FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,
            family==2?L"Segoe MDL2 Assets":family==1?L"Segoe UI":L"Microsoft YaHei UI");
        return pool[k];
    }
    ~Fonts() { for(auto f:pool) DeleteObject(f.second); }
};
struct Canvas {
    HDC dc;
    Fonts& fonts;
    void rect(int x,int y,int w,int h,COLORREF c,int r=0,COLORREF border=CLR_INVALID) {
        if (w<1 || h<1) return;
        if (!r) {
            RECT a={x,y,x+w,y+h};
            SetDCBrushColor(dc,c);
            FillRect(dc,&a,(HBRUSH)GetStockObject(DC_BRUSH));
            return;
        }
        using namespace Gdiplus;
        Graphics g(dc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        GraphicsPath p;
        int d=2*r;
        p.AddArc(x,y,d,d,180,90); p.AddArc(x+w-d-1,y,d,d,270,90);
        p.AddArc(x+w-d-1,y+h-d-1,d,d,0,90); p.AddArc(x,y+h-d-1,d,d,90,90);
        p.CloseFigure();
        SolidBrush b(Color(GetRValue(c),GetGValue(c),GetBValue(c)));
        g.FillPath(&b,&p);
        if (border!=CLR_INVALID) {
            Pen pen(Color(GetRValue(border),GetGValue(border),GetBValue(border)),1);
            g.DrawPath(&pen,&p);
        }
    }
    void text(int x,int y,int w,int h,const wstring& s,int size=15,COLORREF color=ink,
              bool bold=false,int align=DT_LEFT,int family=0) {
        RECT a={x,y,x+w,y+h};
        auto old=SelectObject(dc,fonts.get(size,bold,family));
        SetBkMode(dc,TRANSPARENT); SetTextColor(dc,color);
        DrawTextW(dc,s.c_str(),-1,&a,align|DT_NOPREFIX|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        SelectObject(dc,old);
    }
    void icon(int x,int y,int size,wchar_t c,COLORREF col) {
        text(x,y,size+4,size+4,wstring(1,c),size,col,false,DT_CENTER,2);
    }
    void logo(int x,int y) {
        rect(x,y,42,42,mint,11);
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        Gdiplus::Pen p(Gdiplus::Color(12,54,70),2.8f);
        p.SetLineJoin(Gdiplus::LineJoinRound);
        Gdiplus::Point points[]={{x+6,y+22},{x+13,y+22},{x+18,y+10},
          {x+24,y+32},{x+29,y+20},{x+36,y+20}};
        g.DrawLines(&p,points,6);
    }
};
}
#endif
