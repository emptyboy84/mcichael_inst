1. 개발 환경 및 기술 스택 (Tech Stack)

OS: Windows (MinGW 64-bit 환경 선호) 


Language: C++ 


Compiler: g++ (MSYS2 MinGW 64-bit) 

Libraries:


<mmsystem.h>: MIDI 제어 및 시스템 타이머 활용 


winmm.lib: Windows Multimedia API 연결 


gdi32.lib: 악보 및 가사 렌더링을 위한 그래픽 라이브러리 

2. 핵심 기능 요구사항 (Core Requirements)

MIDI 초기화: 윈도우 프로시저(WndProc)의 WM_CREATE 메시지 발생 시 midiOutOpen을 호출하여 기본 출력 장치(Microsoft GS Wavetable Synth)를 활성화해야 합니다. 


실시간 연주 제어: midiOutShortMsg를 사용하여 Note On/Off 메시지를 전송하고, 벨로시티(누르는 세기)를 조절할 수 있어야 합니다. 


재생 알고리즘: 외부 MIDI 파일(.mid) 또는 내장된 MIDI 명령어 배열을 읽어 정해진 박자에 맞춰 소리를 내는 루프를 구현합니다. 

3. UI/UX 디자인 (미가엘 스타일 벤치마킹)

화면 구성: 상단과 하단으로 나뉜 2단 악보 출력 영역을 생성합니다. 


가사 동기화: 재생되는 MIDI 틱(Tick)에 맞춰 가사 텍스트의 색상이 변하는 하이라이트 기능을 포함합니다. 


상태 정보: 현재 템포(속도), 키(음정), 곡 번호를 화면 일측에 표시합니다. 

4. 빌드 가이드 (Build Instruction)
컴파일 시 다음 라이브러리를 반드시 링크해야 함: -lwinmm -lgdi32 

빌드 명령어 예시: g++ main.cpp -o accompaniment.exe -lwinmm -lgdi32 
----------여기까지완성함------------------

5.진짜 미가엘 반주기처럼 만들려면 소스 코드 안에 음을 일일이 적는 게 아니라, 외부 파일에서 데이터를 가져와야 합니다. 제가 제안하는 다음 하네스 모듈은 두 가지입니다.

-외부 데이터 파서 (Song Loader) 모듈 📁
현재는 sequence 배열에 노래가 직접 적혀 있습니다. 이를 별도의 .txt나 .json 혹은 .mid 파일에서 읽어오는 기능을 추가해야 합니다. 그래야 우리가 궁금해했던 "inst(미디파일)" 데이터를 프로그램에 주입할 수 있습니다.

-2단 악보(2-Tier Staff) 렌더링 🎼
미가엘 반주기의 시그니처인 **"상단은 현재 마디, 하단은 다음 마디"**를 보여주는 로직입니다.

작동 원리: 전체 음표를 '마디' 단위로 쪼갠 뒤, currentTick이 위치한 마디는 위쪽에, 그 다음 마디는 아래쪽에 그리도록 DrawMusicStaff 함수를 업그레이드합니다.