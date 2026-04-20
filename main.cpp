#ifndef UNICODE
#define UNICODE
#endif

#include <windows.h>
#include <mmsystem.h>
#include <iostream>
#include <vector>
#include <string>
#include <algorithm>

// MIDI 데이터 구조체 (C++ 스타일)
struct MidiNote {
    int pitch;
    int startTime;
    int duration;
    std::wstring lyric;

    MidiNote(int p, int start, int dur, const std::wstring& lyr)
        : pitch(p), startTime(start), duration(dur), lyric(lyr) {}
};

class MidiPlayerApp {
public:
    MidiPlayerApp() 
        : hMidiOut(nullptr), tempo(120), key(0), songNo(1004),
          currentTick(0), currentNoteIdx(-1), activePitch(-1), isPlaying(false) {
        
        // 시퀀스 데이터 초기화
        sequence = {
            {60, 0, 500, L"만"}, {62, 500, 500, L"나"},
            {64, 1000, 500, L"서"}, {65, 1500, 500, L"반"},
            {67, 2000, 500, L"갑"}, {69, 2500, 500, L"습"},
            {71, 3000, 500, L"니"}, {72, 3500, 500, L"다"}
        };
    }

    ~MidiPlayerApp() {
        StopMidi();
        if (hMidiOut) {
            midiOutClose(hMidiOut);
        }
    }

    bool Initialize(HWND hwnd) {
        if (midiOutOpen(&hMidiOut, MIDI_MAPPER, 0, 0, CALLBACK_NULL) == MMSYSERR_NOERROR) {
            SetTimer(hwnd, 2, 10, nullptr);
            isPlaying = true;
            return true;
        }
        return false;
    }

    void OnTimer(HWND hwnd) {
        if (!isPlaying) return;

        currentTick += (tempo / 5);

        // 1. Note Off 체크
        if (activePitch != -1) {
            if (currentTick >= sequence[currentNoteIdx].startTime + sequence[currentNoteIdx].duration) {
                SendMidi(0x80, activePitch, 0);
                activePitch = -1;
            }
        }

        // 2. 새로운 음 재생 체크
        for (size_t i = 0; i < sequence.size(); ++i) {
            if (currentTick >= sequence[i].startTime && currentTick < sequence[i].startTime + 50) {
                if (currentNoteIdx != (int)i) {
                    if (activePitch != -1) SendMidi(0x80, activePitch, 0);

                    currentNoteIdx = (int)i;
                    activePitch = sequence[i].pitch;
                    SendMidi(0x90, activePitch, 0x7F);
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
            }
        }

        // 3. 루프 처리
        if (currentTick > 4000) {
            currentTick = 0;
            currentNoteIdx = -1;
            StopMidi();
            activePitch = -1;
        }
    }

    void OnPaint(HWND hwnd) {
        PAINTSTRUCT ps;
        HDC hdcReal = BeginPaint(hwnd, &ps);

        RECT rect;
        GetClientRect(hwnd, &rect);
        int width = rect.right;
        int height = rect.bottom;

        // 더블 버퍼링
        HDC hdc = CreateCompatibleDC(hdcReal);
        HBITMAP hbm = CreateCompatibleBitmap(hdcReal, width, height);
        SelectObject(hdc, hbm);

        DrawBackground(hdc, width, height);
        DrawDashboard(hdc, width, height);
        DrawMusicStaff(hdc, width, height);
        DrawLyrics(hdc, width, height);

        BitBlt(hdcReal, 0, 0, width, height, hdc, 0, 0, SRCCOPY);

        DeleteObject(hbm);
        DeleteDC(hdc);
        EndPaint(hwnd, &ps);
    }

    void OnKeyDown(HWND hwnd, WPARAM wParam) {
        switch (wParam) {
            case VK_UP: tempo += 5; break;
            case VK_DOWN: tempo = std::max(20, tempo - 5); break;
            case VK_RIGHT: key++; break;
            case VK_LEFT: key--; break;
            case VK_SPACE: SendMidi(0x90, 60, 0x7F); break;
        }
        InvalidateRect(hwnd, nullptr, FALSE);
    }

private:
    void SendMidi(int status, int data1, int data2) {
        if (hMidiOut) {
            DWORD msg = status | (data1 << 8) | (data2 << 16);
            midiOutShortMsg(hMidiOut, msg);
        }
    }

    void StopMidi() {
        if (hMidiOut) midiOutReset(hMidiOut);
    }

    void DrawBackground(HDC hdc, int w, int h) {
        for (int i = 0; i < h; i++) {
            HBRUSH brush = CreateSolidBrush(RGB(15 + (i * 20 / h), 15 + (i * 25 / h), 30 + (i * 30 / h)));
            RECT r = {0, i, w, i + 1};
            FillRect(hdc, &r, brush);
            DeleteObject(brush);
        }
    }

    void DrawDashboard(HDC hdc, int w, int h) {
        HBRUSH boxBrush = CreateSolidBrush(RGB(30, 35, 50));
        RECT boardRect = { (int)(w * 0.75), 20, w - 20, h - 20 };
        FillRect(hdc, &boardRect, boxBrush);
        DeleteObject(boxBrush);

        HPEN borderPen = CreatePen(PS_SOLID, 2, RGB(0, 180, 255));
        SelectObject(hdc, borderPen);
        SelectObject(hdc, GetStockObject(NULL_BRUSH));
        RoundRect(hdc, boardRect.left, boardRect.top, boardRect.right, boardRect.bottom, 15, 15);
        DeleteObject(borderPen);

        SetBkMode(hdc, TRANSPARENT);
        HFONT titleFont = CreateFont(32, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_OUTLINE_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, VARIABLE_PITCH, L"Malgun Gothic");
        HFONT subFont = CreateFont(22, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_OUTLINE_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, VARIABLE_PITCH, L"Malgun Gothic");
        
        SelectObject(hdc, titleFont);
        SetTextColor(hdc, RGB(0, 255, 255));
        TextOut(hdc, boardRect.left + 25, boardRect.top + 30, L"DASHBOARD", 9);

        SelectObject(hdc, subFont);
        SetTextColor(hdc, RGB(255, 255, 255));
        std::wstring sNo = L"곡 번호: " + std::to_wstring(songNo);
        std::wstring sTempo = L"템포: " + std::to_wstring(tempo) + L" BPM";
        std::wstring sKey = L"조성(Key): " + std::to_wstring(key);

        TextOut(hdc, boardRect.left + 25, boardRect.top + 100, sNo.c_str(), (int)sNo.length());
        TextOut(hdc, boardRect.left + 25, boardRect.top + 140, sTempo.c_str(), (int)sTempo.length());
        TextOut(hdc, boardRect.left + 25, boardRect.top + 180, sKey.c_str(), (int)sKey.length());

        DeleteObject(titleFont);
        DeleteObject(subFont);
    }

    void DrawMusicStaff(HDC hdc, int w, int h) {
        HPEN staffPen = CreatePen(PS_SOLID, 1, RGB(70, 75, 90));
        SelectObject(hdc, staffPen);
        int staffYBase = h / 3;
        int spacing = 12;
        for (int i = 0; i < 5; i++) {
            MoveToEx(hdc, 50, staffYBase + (i * spacing), nullptr);
            LineTo(hdc, (int)(w * 0.7), staffYBase + (i * spacing));
        }
        DeleteObject(staffPen);

        HBRUSH noteBrush = CreateSolidBrush(RGB(200, 200, 200));
        HBRUSH activeBrush = CreateSolidBrush(RGB(255, 255, 0));
        HPEN notePen = CreatePen(PS_SOLID, 1, RGB(255, 255, 255));
        SelectObject(hdc, notePen);

        for (size_t i = 0; i < sequence.size(); ++i) {
            int nX = 100 + ((int)i * 80);
            int nY = staffYBase + 30 + ((60 - sequence[i].pitch) * spacing / 2);
            SelectObject(hdc, (int)i == currentNoteIdx ? activeBrush : noteBrush);
            if ((int)i == currentNoteIdx) Ellipse(hdc, nX - 2, nY - 7, nX + 17, nY + 7);
            else Ellipse(hdc, nX, nY - 5, nX + 15, nY + 5);
            MoveToEx(hdc, nX + 14, nY, nullptr);
            LineTo(hdc, nX + 14, nY - 35);
        }
        DeleteObject(noteBrush);
        DeleteObject(activeBrush);
        DeleteObject(notePen);
    }

    void DrawLyrics(HDC hdc, int w, int h) {
        HFONT lyricFont = CreateFont(40, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_OUTLINE_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, VARIABLE_PITCH, L"Malgun Gothic");
        SelectObject(hdc, lyricFont);
        int lx = 100, ly = h - 120;
        for (size_t i = 0; i < sequence.size(); ++i) {
            SetTextColor(hdc, RGB(0, 0, 0));
            TextOut(hdc, lx + 2, ly + 2, sequence[i].lyric.c_str(), (int)sequence[i].lyric.length());
            SetTextColor(hdc, (int)i <= currentNoteIdx ? RGB(255, 255, 0) : RGB(200, 200, 200));
            TextOut(hdc, lx, ly, sequence[i].lyric.c_str(), (int)sequence[i].lyric.length());
            lx += 70;
        }
        DeleteObject(lyricFont);
    }

    HMIDIOUT hMidiOut;
    std::vector<MidiNote> sequence;
    int tempo, key, songNo;
    int currentTick, currentNoteIdx, activePitch;
    bool isPlaying;
};

// 정적 윈도우 프로시저
LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    auto app = reinterpret_cast<MidiPlayerApp*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));

    switch (uMsg) {
        case WM_CREATE: {
            auto pcs = reinterpret_cast<CREATESTRUCT*>(lParam);
            app = reinterpret_cast<MidiPlayerApp*>(pcs->lpCreateParams);
            SetWindowLongPtr(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
            app->Initialize(hwnd);
            return 0;
        }
        case WM_TIMER: if (app) app->OnTimer(hwnd); return 0;
        case WM_PAINT: if (app) app->OnPaint(hwnd); return 0;
        case WM_KEYDOWN: if (app) app->OnKeyDown(hwnd, wParam); return 0;
        case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

int main() {
    std::cout << "Starting C++ Refactored MIDI Player..." << std::endl;

    MidiPlayerApp app;
    HINSTANCE hInst = GetModuleHandle(nullptr);
    const wchar_t CLASS_NAME[] = L"MidiPlayerClass";

    WNDCLASS wc = {};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInst;
    wc.lpszClassName = CLASS_NAME;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);

    RegisterClass(&wc);

    HWND hwnd = CreateWindowEx(0, CLASS_NAME, L"Modern C++ MIDI Player", WS_OVERLAPPEDWINDOW,
                               CW_USEDEFAULT, CW_USEDEFAULT, 1000, 600,
                               nullptr, nullptr, hInst, &app);

    if (!hwnd) return 0;

    ShowWindow(hwnd, SW_SHOW);

    MSG msg = {};
    while (GetMessage(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    return 0;
}
