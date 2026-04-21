#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <map>

void write_varlen(std::vector<unsigned char>& buf, unsigned int val) {
    unsigned int buffer = val & 0x7F;
    while ((val >>= 7) > 0) {
        buffer <<= 8;
        buffer |= 0x80;
        buffer += (val & 0x7F);
    }
    while (true) {
        buf.push_back(buffer & 0xFF);
        if (buffer & 0x80) buffer >>= 8;
        else break;
    }
}

std::vector<unsigned char> make_track(const std::vector<std::pair<unsigned int, std::vector<unsigned char>>>& events) {
    std::vector<unsigned char> track_data;
    for (auto& ev : events) {
        write_varlen(track_data, ev.first);
        track_data.insert(track_data.end(), ev.second.begin(), ev.second.end());
    }
    write_varlen(track_data, 0);
    track_data.push_back(0xFF); track_data.push_back(0x2F); track_data.push_back(0x00);

    std::vector<unsigned char> res = {'M', 'T', 'r', 'k'};
    unsigned int len = track_data.size();
    res.push_back((len >> 24) & 0xFF);
    res.push_back((len >> 16) & 0xFF);
    res.push_back((len >> 8) & 0xFF);
    res.push_back(len & 0xFF);
    res.insert(res.end(), track_data.begin(), track_data.end());
    return res;
}

void create_midi(int num, const std::vector<std::string>& lyrics) {
    std::vector<unsigned char> header = {
        'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0x01, 0xE0 // 480 PPQN
    };
    
    std::vector<std::pair<unsigned int, std::vector<unsigned char>>> events;
    int pitch = 60 + (num % 12);
    for (const auto& syllable : lyrics) {
        std::vector<unsigned char> lyric_ev = {0xFF, 0x05};
        std::vector<unsigned char> len_buf;
        write_varlen(len_buf, syllable.size());
        lyric_ev.insert(lyric_ev.end(), len_buf.begin(), len_buf.end());
        for(char c : syllable) lyric_ev.push_back(c);
        events.push_back({0, lyric_ev});
        events.push_back({0, {0x90, (unsigned char)pitch, 0x64}});
        events.push_back({480, {0x80, (unsigned char)pitch, 0x00}});
        pitch++;
    }
    
    std::vector<unsigned char> track = make_track(events);
    
    std::string filename = std::to_string(num) + ".mid";
    std::ofstream f(filename, std::ios::binary);
    f.write((char*)header.data(), header.size());
    f.write((char*)track.data(), track.size());
}

int main() {
    std::map<int, std::vector<std::string>> hymns = {
        {1, {"만", "복", "의", "근", "원"}},
        {2, {"찬", "양", "성", "부", "성", "자", "성", "령"}},
        {3, {"성", "부", "성", "자", "성", "령", "께"}},
        {4, {"성", "부", "성", "자", "성", "령"}},
        {5, {"이", "천", "지", "만", "물", "창", "조", "하", "신"}},
        {6, {"목", "소", "리", "높", "여", "서"}},
        {7, {"성", "부", "성", "자", "성", "령"}},
        {8, {"거", "룩", "거", "룩", "거", "룩"}},
        {9, {"하", "늘", "에", "가", "득", "찬", "영", "광", "의", "하", "나", "님"}},
        {10, {"전", "능", "왕", "오", "셔", "서"}},
        {645, {"새", "찬", "송", "가", "마", "지", "막", "곡"}}
    };
    
    for (auto& h : hymns) {
        create_midi(h.first, h.second);
        std::cout << h.first << ".mid generated." << std::endl;
    }
    return 0;
}
