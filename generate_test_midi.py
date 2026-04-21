import struct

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
    # End of Track
    track_data += write_varlen(0) + b'\xFF\x2F\x00'
    return b'MTrk' + struct.pack('>I', len(track_data)) + track_data

def create_midi(): 
    # 480 ticks per quarter note
    header = b'MThd' + struct.pack('>IHHH', 6, 0, 1, 480)
    
    events = [
        # lyric: "만"
        (0, b'\xFF\x05\x03\xeb\xa7\x8c'),
        (0, b'\x90\x3c\x64'),
        (480, b'\x80\x3c\x00'),
        
        # lyric: "나"
        (0, b'\xFF\x05\x03\xeb\x82\x98'),
        (0, b'\x90\x3e\x64'),
        (480, b'\x80\x3e\x00'),
        
        # lyric: "서"
        (0, b'\xFF\x05\x03\xec\x84\x9c'),
        (0, b'\x90\x40\x64'),
        (480, b'\x80\x40\x00'),
        
        # lyric: "반"
        (0, b'\xFF\x05\x03\xeb\xb0\x98'),
        (0, b'\x90\x41\x64'),
        (480, b'\x80\x41\x00'),
    ]
    
    track = make_track(events)
    
    with open("1004.mid", "wb") as f:
        f.write(header)
        f.write(track)

create_midi()
