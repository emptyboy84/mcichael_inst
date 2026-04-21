import struct
import os

def write_varlen(val):
    buf = []
    buf.append(val & 0x7F)
    val >>= 7
    while val:
        buf.append((val & 0x7F) | 0x80)
        val >>= 7
    return bytes(reversed(buf))

def make_track(events):
    track_data = b''
    for dt, msg in events:
        track_data += write_varlen(dt) + msg
    track_data += write_varlen(0) + b'\xFF\x2F\x00'
    return b'MTrk' + struct.pack('>I', len(track_data)) + track_data

hymns = {
    1: ["만", "복", "의", "근", "원"],
    2: ["찬", "양", "성", "부", "성", "자", "성", "령"],
    3: ["성", "부", "성", "자", "성", "령", "께"],
    4: ["성", "부", "성", "자", "성", "령"],
    5: ["이", "천", "지", "만", "물", "창", "조", "하", "신"],
    6: ["목", "소", "리", "높", "여", "서"],
    7: ["성", "부", "성", "자", "성", "령"],
    8: ["거", "룩", "거", "룩", "거", "룩"],
    9: ["하", "늘", "에", "가", "득", "찬", "영", "광", "의", "하", "나", "님"],
    10: ["전", "능", "왕", "오", "셔", "서"]
}

def create_midi(num, lyrics):
    header = b'MThd' + struct.pack('>IHHH', 6, 0, 1, 480)
    events = []
    
    pitch = 60 + (num % 12) # 약간씩 음높이를 다르게
    for syllable in lyrics:
        # 가사 이벤트 추가 (UTF-8 인코딩)
        encoded_lyric = syllable.encode('utf-8')
        lyric_event = b'\xFF\x05' + write_varlen(len(encoded_lyric)) + encoded_lyric
        events.append((0, lyric_event))
        
        # Note On
        events.append((0, bytes([0x90, pitch, 0x64])))
        # Note Off (1박자 뒤)
        events.append((480, bytes([0x80, pitch, 0x00])))
        pitch += 1
        
    track = make_track(events)
    
    with open(f"{num}.mid", "wb") as f:
        f.write(header)
        f.write(track)

# 1장부터 10장까지 미디 파일 생성
for num, lyrics in hymns.items():
    create_midi(num, lyrics)
    print(f"{num}.mid 생성 완료!")

print("테스트용 찬송가 미디 파일 10개 생성 완료!")
