/*
 * [컴파일 명령어 안내]
 * g++ main.cpp -o Win32BasicApp.exe -lwinmm -lgdi32
 * (중요: -lwinmm 플래그가 없으면 MIDI 소리 관련 에러가 발생합니다!)
 */

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define NOMINMAX // windows.h의 max 매크로와 std::max 충돌 방지

#include <algorithm>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

// Win32 API 기본 헤더 (반드시 먼저 포함)
#include <windows.h>

// MIDI 연주를 위한 멀티미디어 헤더 (반드시 windows.h 이후에 위치)
#include <mmsystem.h>

// [1] 음표 하나를 표현하는 구조체
struct MidiNote {
  int pitch;          // 음의 높이 (60 = 가온 다)
  int startTime;      // 연주 시작 시점 (Tick 단위)
  int duration;       // 연주 지속 시간 (Tick 단위)
  std::wstring lyric; // 해당 음표에 붙는 가사

  MidiNote(int p, int start, int dur, const std::wstring &lyr)
      : pitch(p), startTime(start), duration(dur), lyric(lyr) {}
};

// [2] 메인 애플리케이션 클래스
class MidiPlayerApp {
public:
  struct ActiveNote { int pitch; int endTime; };
  std::vector<ActiveNote> activeNotes;

  MidiPlayerApp()
      : hMidiOut(nullptr), tempo(120), key(0), songNo(1), currentTick(0),
        currentNoteIdx(0), isPlaying(false) {

    // 생성 시점에 외부 파일(1004.txt)을 로드 시도
    if (!LoadSong(songNo)) {
      // 파일 로드 실패 시 보여줄 기본 멜로디 (하드코딩)
      sequence = {{60, 0, 480, L"만"},    {62, 480, 480, L"나"},
                  {64, 960, 480, L"서"},  {65, 1440, 480, L"반"},
                  {67, 1920, 480, L"갑"}, {69, 2400, 480, L"습"},
                  {71, 2880, 480, L"니"}, {72, 3360, 480, L"다"}};
    }
  }

  // 소멸자: 프로그램 종료 시 MIDI 장치를 닫음
  ~MidiPlayerApp() {
    StopMidi();
    if (hMidiOut) {
      midiOutClose(hMidiOut);
    }
  }

  // [초기화] MIDI 출력 장치를 열고 타이머를 시작함
  bool Initialize(HWND hwnd) {
    // MIDI_MAPPER를 통해 기본 신디사이저 연결
    if (midiOutOpen(&hMidiOut, MIDI_MAPPER, 0, 0, CALLBACK_NULL) ==
        MMSYSERR_NOERROR) {
      std::cout << "MIDI Device Opened Successfully." << std::endl;
      SendMidi(0xC0, 0, 0);   // 악기 설정 (0번: 피아노)
      SendMidi(0xB0, 7, 127); // 볼륨 설정 (최대)

      // 약 10ms 단위로 타이머(WM_TIMER) 이벤트 발생시킴
      SetTimer(hwnd, 2, 10, nullptr);
      isPlaying = true;
      return true;
    } else {
      MessageBox(hwnd, L"MIDI 출력 장치를 열 수 없습니다.", L"ERROR", MB_OK);
      return false;
    }
  }

  // [타이머 처리] 시간에 맞춰 음표를 연주하고 화면을 갱신함
  void OnTimer(HWND hwnd) {
    if (!isPlaying || sequence.empty()) return;

    // 현재Tick(시간)을 템포에 맞춰 증가시킴
    currentTick += (tempo / 12);

    // 음표 끄기 (Note Off)
    for (auto it = activeNotes.begin(); it != activeNotes.end(); ) {
        if (currentTick >= it->endTime) {
            SendMidi(0x80, it->pitch, 0); // Note Off
            it = activeNotes.erase(it);
        } else {
            ++it;
        }
    }

    // 새 음표 켜기 (Note On)
    bool notesStarted = false;
    while (currentNoteIdx < (int)sequence.size() && currentTick >= sequence[currentNoteIdx].startTime) {
        int p = sequence[currentNoteIdx].pitch + key;
        SendMidi(0x90, p, 0x7F);  // Note On
        activeNotes.push_back({p, sequence[currentNoteIdx].startTime + sequence[currentNoteIdx].duration});
        currentNoteIdx++;
        notesStarted = true;
    }

    if (notesStarted) {
        InvalidateRect(hwnd, nullptr, FALSE); // 화면 갱신 유도
    }

    // 곡이 끝나면(약 4마디 이상 지나면) 처음으로 되돌림
    int maxTick = sequence.empty() ? 4000 : sequence.back().startTime + sequence.back().duration + 1000;
    if (currentTick > maxTick) {
        currentTick = 0;
        currentNoteIdx = 0;
        StopMidi();
        InvalidateRect(hwnd, nullptr, FALSE);
    }
  }

  // [화면 그리기] 더블 버퍼링 기법을 사용하여 깜빡임 없이 그림
  void OnPaint(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC hdcReal = BeginPaint(hwnd, &ps); // 진짜 윈도우 도화지

    RECT rect;
    GetClientRect(hwnd, &rect);
    int width = rect.right;
    int height = rect.bottom;

    if (width > 0 && height > 0) {
      // (1) 메모리에 가상 도화지(Memory DC)를 만듦
      HDC hdc = CreateCompatibleDC(hdcReal);
      HBITMAP hbm = CreateCompatibleBitmap(hdcReal, width, height);
      HBITMAP hOldBmp = (HBITMAP)SelectObject(hdc, hbm);

      // (2) 가상 도화지에 차례대로 그림
      DrawBackground(hdc, width, height); // 배경 그라데이션
      DrawDashboard(hdc, width, height);  // 우측 정보판(템포, 조 등)
      DrawMusicStaff(hdc, width, height); // 중앙 2단 악보 엔진

      // (3) 완성된 가상 도화지를 실제 윈도우 도화지로 한 번에 복사(BitBlt)
      BitBlt(hdcReal, 0, 0, width, height, hdc, 0, 0, SRCCOPY);

      // 사용한 지우개/붓 해제 (GDI 리소스 누수 방지)
      SelectObject(hdc, hOldBmp);
      DeleteObject(hbm);
      DeleteDC(hdc);
    }
    EndPaint(hwnd, &ps);
  }

  // [키보드 처리] 화살표 키 등으로 템포 조절 및 조성 변경 지원
  void OnKeyDown(HWND hwnd, WPARAM wParam) {
    switch (wParam) {
    case VK_UP:
      tempo += 5;
      break; // 템포 업
    case VK_DOWN:
      tempo = std::max(20, tempo - 5);
      break; // 템포 다운
    case VK_RIGHT:
      key++;
      break; // 조성 올림 (#)
    case VK_LEFT:
      key--;
      break; // 조성 내림 (b)
    case VK_NEXT: // Page Down
      songNo = std::max(1, songNo - 1);
      currentTick = 0;
      currentNoteIdx = 0;
      StopMidi();
      LoadSong(songNo);
      break;
    case VK_PRIOR: // Page Up
      songNo = std::min(645, songNo + 1);
      currentTick = 0;
      currentNoteIdx = 0;
      StopMidi();
      LoadSong(songNo);
      break;
    case VK_SPACE:
      SendMidi(0x90, 60 + key, 0x7F); // 스페이스바 누르면 소리 테스트
      break;
    }
    InvalidateRect(hwnd, nullptr, FALSE); // 설정 변경 후 화면 갱신
  }

private:
  // [데이터 로더] 실제 Standard MIDI File(.mid) 파싱
  bool LoadSong(int no) {
    std::wstring filename = std::to_wstring(no) + L".mid";
    std::string filenameStr(filename.begin(), filename.end());
    std::ifstream file(filenameStr, std::ios::binary);
    if (!file.is_open()) return false;

    sequence.clear();
        
    auto read32 = [](std::ifstream& f) -> unsigned int {
        unsigned char b[4]; f.read((char*)b, 4);
        return (b[0] << 24) | (b[1] << 16) | (b[2] << 8) | b[3];
    };
    auto read16 = [](std::ifstream& f) -> unsigned int {
        unsigned char b[2]; f.read((char*)b, 2);
        return (b[0] << 8) | b[1];
    };
    auto readVarLen = [](std::ifstream& f) -> unsigned int {
        unsigned int val = 0; unsigned char b;
        do { f.read((char*)&b, 1); val = (val << 7) + (b & 0x7F); } while (b & 0x80);
        return val;
    };

    char chunkId[5] = {0};
    file.read(chunkId, 4);
    if (std::string(chunkId) != "MThd") return false;
        
    read32(file); // headerLen
    read16(file); // format
    unsigned int numTracks = read16(file);
    unsigned int division = read16(file); // PPQN

    // 1920 틱(1마디) 기준 내부 시스템(480 PPQN 가정)에 맞추기 위한 스케일
    double tickScale = 480.0 / division;

    struct TempNote { int pitch; int start; std::wstring lyric; };
    std::vector<TempNote> pendingNotes;

    for (unsigned int trk = 0; trk < numTracks; ++trk) {
        file.read(chunkId, 4);
        if (file.eof() || std::string(chunkId) != "MTrk") break;
            
        unsigned int trackLen = read32(file);
        std::streampos trackEnd = file.tellg() + (std::streamoff)trackLen;
            
        unsigned int currentTick = 0;
        unsigned char runningStatus = 0;
        std::wstring currentLyric = L"";

        while (file.tellg() < trackEnd && file.good()) {
            unsigned int delta = readVarLen(file);
            currentTick += delta;
                
            unsigned char status;
            file.read((char*)&status, 1);
                
            if (status < 0x80) {
                status = runningStatus;
                file.seekg(-1, std::ios_base::cur);
            } else {
                runningStatus = status;
            }
                
            if (status == 0xFF) { // Meta Event
                unsigned char metaType; file.read((char*)&metaType, 1);
                unsigned int len = readVarLen(file);
                    
                if (metaType == 0x01 || metaType == 0x05) { // Text or Lyric
                    std::string text(len, '\0');
                    file.read(&text[0], len);
                    int size_needed = MultiByteToWideChar(CP_UTF8, 0, &text[0], (int)text.size(), NULL, 0);
                    if (size_needed == 0) {
                        size_needed = MultiByteToWideChar(CP_ACP, 0, &text[0], (int)text.size(), NULL, 0);
                        currentLyric.resize(size_needed, 0);
                        MultiByteToWideChar(CP_ACP, 0, &text[0], (int)text.size(), &currentLyric[0], size_needed);
                    } else {
                        currentLyric.resize(size_needed, 0);
                        MultiByteToWideChar(CP_UTF8, 0, &text[0], (int)text.size(), &currentLyric[0], size_needed);
                    }
                } else {
                    file.seekg(len, std::ios_base::cur);
                }
            } else if (status == 0xF0 || status == 0xF7) { // SysEx
                unsigned int len = readVarLen(file);
                file.seekg(len, std::ios_base::cur);
            } else {
                unsigned char data1, data2 = 0;
                file.read((char*)&data1, 1);
                if ((status & 0xF0) != 0xC0 && (status & 0xF0) != 0xD0) file.read((char*)&data2, 1);
                    
                int cmd = status & 0xF0;
                if (cmd == 0x90 && data2 > 0) { // Note On
                    pendingNotes.push_back({data1, (int)(currentTick * tickScale), currentLyric});
                    currentLyric = L""; // Clear used lyric
                } else if (cmd == 0x80 || (cmd == 0x90 && data2 == 0)) { // Note Off
                    for (auto it = pendingNotes.begin(); it != pendingNotes.end(); ++it) {
                        if (it->pitch == data1) {
                            int dur = (int)(currentTick * tickScale) - it->start;
                            sequence.push_back(MidiNote(it->pitch, it->start, dur, it->lyric));
                            pendingNotes.erase(it);
                            break;
                        }
                    }
                }
            }
        }
    }

    std::sort(sequence.begin(), sequence.end(), [](const MidiNote& a, const MidiNote& b) {
        return a.startTime < b.startTime;
    });

    std::cout << "Loaded Song " << no << " with " << sequence.size() << " notes." << std::endl;
    return !sequence.empty();
  }

  // [MIDI 발사] 장치에 3바이트 쇼트 메시지를 전달함
  void SendMidi(int status, int data1, int data2) {
    if (hMidiOut) {
      DWORD msg = status | (data1 << 8) | (data2 << 16);
      midiOutShortMsg(hMidiOut, msg);
    }
  }

  // [음악 정지] 모든 악기 소리를 즉시 끔
  void StopMidi() {
    if (hMidiOut) {
      for (auto& an : activeNotes) {
          SendMidi(0x80, an.pitch, 0); 
      }
      activeNotes.clear();
      midiOutReset(hMidiOut);
    }
  }

  // [배경 그리기] 어두운 네이비색 그라데이션 구현
  void DrawBackground(HDC hdc, int w, int h) {
    for (int i = 0; i < h; i++) {
      int r = 10 + (i * 20 / h);
      int g = 15 + (i * 10 / h);
      int b = 45 + (i * 30 / h);
      HBRUSH brush = CreateSolidBrush(RGB(r, g, b));
      RECT r_rect = {0, i, w, i + 1};
      FillRect(hdc, &r_rect, brush);
      DeleteObject(brush);
    }
  }

  // [정보판 그리기] 현재 곡의 정보를 우측 대시보드에 표시
  void DrawDashboard(HDC hdc, int w, int h) {
    HBRUSH boxBrush = CreateSolidBrush(RGB(20, 20, 40));
    RECT boardRect = {(int)(w * 0.72), 20, w - 20, h - 20};
    FillRect(hdc, &boardRect, boxBrush);
    DeleteObject(boxBrush);

    HPEN borderPen = CreatePen(PS_SOLID, 3, RGB(0, 200, 255));
    HPEN oldPen = (HPEN)SelectObject(hdc, borderPen);
    HBRUSH oldBrush =
        (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH)); // 채우기 없음
    RoundRect(hdc, boardRect.left, boardRect.top, boardRect.right,
              boardRect.bottom, 20, 20);

    SetBkMode(hdc, TRANSPARENT);
    HFONT titleFont =
        CreateFont(36, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                   OUT_OUTLINE_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                   VARIABLE_PITCH, L"Malgun Gothic");
    HFONT infoFont =
        CreateFont(24, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                   OUT_OUTLINE_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                   VARIABLE_PITCH, L"Malgun Gothic");

    HFONT oldFont = (HFONT)SelectObject(hdc, titleFont);
    SetTextColor(hdc, RGB(0, 255, 255));
    TextOut(hdc, boardRect.left + 30, boardRect.top + 40, L"MICHAEL PRO", 11);

    SelectObject(hdc, infoFont);
    SetTextColor(hdc, RGB(255, 255, 255));
    std::wstring sNo = L"곡 번호: " + std::to_wstring(songNo);
    std::wstring sTitle = L"곡 제목: 반짝반짝 작은별"; 
    std::wstring sTempo =
        L"템포: " + std::to_wstring(tempo) + L" BPM";
    std::wstring sKey = std::wstring(L"조성(Key): ") + (key >= 0 ? L"+" : L"") +
                        std::to_wstring(key);

    TextOut(hdc, boardRect.left + 30, boardRect.top + 110, sNo.c_str(),
            (int)sNo.length());
    TextOut(hdc, boardRect.left + 30, boardRect.top + 155, sTitle.c_str(),
            (int)sTitle.length());
    TextOut(hdc, boardRect.left + 30, boardRect.top + 200, sTempo.c_str(),
            (int)sTempo.length());
    TextOut(hdc, boardRect.left + 30, boardRect.top + 245, sKey.c_str(),
            (int)sKey.length());

    SelectObject(hdc, oldFont);
    SelectObject(hdc, oldPen);
    SelectObject(hdc, oldBrush);
    DeleteObject(titleFont);
    DeleteObject(infoFont);
    DeleteObject(borderPen);
  }

  // [2단 악보 엔진] 화면을 반으로 나눠 위에는 현재 마디, 아래는 다음 마디를
  // 그림
  void DrawMusicStaff(HDC hdc, int w, int h) {
    int currentMeasure =
        currentTick / 1920; // 4/4박자 기준 한 마디는 대략 1920틱
    // 상단: 현재 연주 마디
    DrawMeasure(hdc, w, currentMeasure, h / 4, true);
    // 하단: 다음 대기 마디
    DrawMeasure(hdc, w, currentMeasure + 1, h / 2 + 50, false);
  }

  // [마디 단위 그리기] 특정 마디 범위의 음표와 오선지를 렌더링함
  void DrawMeasure(HDC hdc, int w, int measure, int staffYBase,
                   bool isCurrentMeasure) {
    HPEN staffPen = CreatePen(PS_SOLID, 1, RGB(70, 75, 90));
    HPEN oldPen = (HPEN)SelectObject(hdc, staffPen);
    int spacing = 12;             // 오선 간격
    for (int i = 0; i < 5; i++) { // 오선 긋기
      MoveToEx(hdc, 50, staffYBase + (i * spacing), nullptr);
      LineTo(hdc, (int)(w * 0.7), staffYBase + (i * spacing));
    }
    SelectObject(hdc, oldPen);
    DeleteObject(staffPen);

    HBRUSH noteBrush = CreateSolidBrush(RGB(200, 200, 200)); // 대기 중인 음표
    HBRUSH activeBrush =
        CreateSolidBrush(RGB(255, 255, 0)); // 현재 연주 중인 음표
    HPEN notePen = CreatePen(PS_SOLID, 1, RGB(255, 255, 255));
    HFONT lyricFont =
        CreateFont(40, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                   OUT_OUTLINE_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                   VARIABLE_PITCH, L"Malgun Gothic");

    oldPen = (HPEN)SelectObject(hdc, notePen);
    HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, noteBrush);
    HFONT oldFont = (HFONT)SelectObject(hdc, lyricFont);

    int measureStartTick = measure * 1920;
    int measureEndTick = measureStartTick + 1920;
    int lineLength = (int)(w * 0.7) - 130;

    for (size_t i = 0; i < sequence.size(); ++i) {
      // 해당 마디의 시간 범위에 포함되는 음표들만 그림
      if (sequence[i].startTime >= measureStartTick &&
          sequence[i].startTime < measureEndTick) {
        int startOffset = sequence[i].startTime - measureStartTick;
        // 틱(Time)을 화면의 가로 좌표(X)로 변환
        int nX = 100 + (startOffset * lineLength / 1920);
        // 음높이(Pitch)를 화면의 세로 좌표(Y)로 변환
        int pitchWithKey = sequence[i].pitch + key;
        int nY = staffYBase + 30 + ((60 - pitchWithKey) * spacing / 2);

        bool isActive = isCurrentMeasure && (currentTick >= sequence[i].startTime) && (currentTick <= sequence[i].startTime + sequence[i].duration);
        SelectObject(hdc, isActive ? activeBrush : noteBrush);

        // 음표 머리와 기둥 그리기
        if (isActive)
          Ellipse(hdc, nX - 2, nY - 7, nX + 17, nY + 7);
        else
          Ellipse(hdc, nX, nY - 5, nX + 15, nY + 5);
        MoveToEx(hdc, nX + 14, nY, nullptr);
        LineTo(hdc, nX + 14, nY - 35);

        // 가사 출력
        SetTextColor(hdc, RGB(0, 0, 0)); // 가사 그림자
        TextOut(hdc, nX - 5 + 2, staffYBase + 70 + 2, sequence[i].lyric.c_str(),
                (int)sequence[i].lyric.length());
        SetTextColor(hdc, isActive ? RGB(255, 255, 0) : RGB(200, 200, 200));
        TextOut(hdc, nX - 5, staffYBase + 70, sequence[i].lyric.c_str(),
                (int)sequence[i].lyric.length());
      }
    }
    SelectObject(hdc, oldPen);
    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldFont);
    DeleteObject(noteBrush);
    DeleteObject(activeBrush);
    DeleteObject(notePen);
    DeleteObject(lyricFont);
  }

  HMIDIOUT hMidiOut;               // MIDI 핸들
  std::vector<MidiNote> sequence;  // 노래 데이터
  int tempo, key, songNo;          // 설정값
  int currentTick, currentNoteIdx; // 현재 상태
  int activePitch;                 // 현재 소리 나는 중인 음표
  bool isPlaying;                  // 재생 상태
};

// [3] 시스템 윈도우 프로시저: 윈도우의 모든 메시지(클릭, 키보드 등)를 여기서
// 처리
LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam,
                            LPARAM lParam) {
  // 윈도우 객체와 C++ 클래스 객체를 연결함
  auto app =
      reinterpret_cast<MidiPlayerApp *>(GetWindowLongPtr(hwnd, GWLP_USERDATA));

  switch (uMsg) {
  case WM_CREATE: {
    // 처음 윈도우가 생성될 때 클래스 포인터를 보관함
    auto pcs = reinterpret_cast<CREATESTRUCT *>(lParam);
    app = reinterpret_cast<MidiPlayerApp *>(pcs->lpCreateParams);
    SetWindowLongPtr(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
    app->Initialize(hwnd);
    return 0;
  }
  case WM_TIMER:
    if (app)
      app->OnTimer(hwnd);
    return 0; // 타이머마다 연주 로직 호출
  case WM_PAINT:
    if (app)
      app->OnPaint(hwnd);
    return 0; // 화면 다시 그릴 때 호출
  case WM_KEYDOWN:
    if (app)
      app->OnKeyDown(hwnd, wParam);
    return 0; // 키보드 눌렸을 때 호출
  case WM_DESTROY:
    PostQuitMessage(0);
    return 0; // 종료
  }
  return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

// [4] 메인 엔트리 포인트
int main() {
  MidiPlayerApp app;
  HINSTANCE hInst = GetModuleHandle(nullptr);
  const wchar_t CLASS_NAME[] = L"MidiPlayerClass";

  WNDCLASS wc = {};
  wc.lpfnWndProc = WindowProc;
  wc.hInstance = hInst;
  wc.lpszClassName = CLASS_NAME;
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  RegisterClass(&wc);

  // 윈도우 창 만들기 (1000x600 사이즈)
  HWND hwnd = CreateWindowEx(0, CLASS_NAME, L"Modern C++ MIDI Player",
                             WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                             1000, 600, nullptr, nullptr, hInst, &app);
  if (!hwnd)
    return 0;

  ShowWindow(hwnd, SW_SHOW);

  // 메시지 루프: 프로그램이 종료될 때까지 무한 반복하며 윈도우 사건을 감시함
  MSG msg = {};
  while (GetMessage(&msg, nullptr, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessage(&msg);
  }
  return 0;
}
