
#include <iostream>
#include <fstream>
#include <vector>
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <string>

using namespace std;

#pragma pack(push, 1)
struct WavHeader {
    char chunkId[4];
    uint32_t chunkSize;
    char format[4];
    char subchunk1Id[4];
    uint32_t subchunk1Size;
    uint16_t audioFormat;
    uint16_t numChannels;
    uint32_t sampleRate;
    uint32_t byteRate;
    uint16_t blockAlign;
    uint16_t bitsPerSample;
    char subchunk2Id[4];
    uint32_t subchunk2Size;
};
#pragma pack(pop)

// Ограничение амплитуды
int16_t clamp_sample(double v) {
    return static_cast<int16_t>(
        std::clamp(v, -32768.0, 32767.0));
}

// Чтение WAV-файла
bool read_wav(const string& path,
              vector<int16_t>& data,
              uint32_t& rate) {
    ifstream file(path, ios::binary);

    if (!file) {
        cout << "File opening error\n";
        return false;
    }

    WavHeader header{};
    file.read(reinterpret_cast<char*>(&header),
              sizeof(WavHeader));

    if (!file ||
        string(header.chunkId, 4) != "RIFF" ||
        string(header.format, 4) != "WAVE" ||
        string(header.subchunk1Id, 4) != "fmt " ||
        string(header.subchunk2Id, 4) != "data" ||
        header.subchunk1Size != 16 ||
        header.audioFormat != 1 ||
        header.numChannels != 1 ||
        header.bitsPerSample != 16 ||
        header.sampleRate == 0 ||
        header.subchunk2Size % 2 != 0) {
        cout << "Unsupported WAV format\n";
        return false;
    }

    rate = header.sampleRate;
    data.resize(header.subchunk2Size / 2);

    file.read(reinterpret_cast<char*>(data.data()),
              header.subchunk2Size);

    return static_cast<bool>(file);
}

// Запись WAV-файла
bool write_wav(const string& path,
               const vector<int16_t>& data,
               uint32_t rate) {
    ofstream file(path, ios::binary);

    if (!file) {
        cout << "File writing error\n";
        return false;
    }

    WavHeader header = {
        {'R', 'I', 'F', 'F'},
        36 + static_cast<uint32_t>(data.size() * 2),
        {'W', 'A', 'V', 'E'},
        {'f', 'm', 't', ' '},
        16,
        1,
        1,
        rate,
        rate * 2,
        2,
        16,
        {'d', 'a', 't', 'a'},
        static_cast<uint32_t>(data.size() * 2)
    };

    file.write(reinterpret_cast<const char*>(&header),
               sizeof(WavHeader));

    file.write(reinterpret_cast<const char*>(data.data()),
               header.subchunk2Size);

    return static_cast<bool>(file);
}

// Генерация синусоидального звука
vector<int16_t> make_sine(double freq,
                          double seconds,
                          double amp,
                          uint32_t rate) {
    const double PI = 3.141592653589793;

    size_t n = static_cast<size_t>(rate * seconds);
    vector<int16_t> data(n);

    for (size_t i = 0; i < n; i++) {
        double sample = 32767.0 * amp *
            sin(2.0 * PI * freq * i / rate);

        data[i] = clamp_sample(sample);
    }

    return data;
}

// Изменение громкости
void change_volume(vector<int16_t>& data,
                   double factor) {
    for (size_t i = 0; i < data.size(); i++) {
        data[i] = clamp_sample(data[i] * factor);
    }
}

// Вариант 2: Fade in / Fade out
void apply_fade(vector<int16_t>& data,
                size_t fade_samples) {
    size_t n = data.size();

    fade_samples = min(fade_samples, n / 2);

    for (size_t i = 0; i < fade_samples; i++) {
        double k = static_cast<double>(i) /
                   fade_samples;

        data[i] = static_cast<int16_t>(data[i] * k);

        data[n - 1 - i] =
            static_cast<int16_t>(
                data[n - 1 - i] * k);
    }
}

int main() {
    uint32_t rate = 44100;
    vector<int16_t> data;
    int choice;

    while (true) {
        cout << "\n=== WAV Audio ===\n";
        cout << "1. Generate sound\n";
        cout << "2. Change volume\n";
        cout << "3. Fade in / Fade out\n";
        cout << "0. Exit\n";
        cout << "Choose: ";

        if (!(cin >> choice))
            break;

        if (choice == 0)
            break;

        if (choice == 1) {
            double freq, seconds, amp;

            cout << "Frequency (Hz): ";
            cin >> freq;

            cout << "Duration (seconds): ";
            cin >> seconds;

            cout << "Amplitude: ";
            cin >> amp;

            if (!cin)
                break;

            rate = 44100;

            if (freq <= 0 || freq >= rate / 2.0 ||
                seconds <= 0 || seconds > 60 ||
                amp < 0 || amp > 10) {
                cout << "Invalid parameters\n";
                continue;
            }

            data = make_sine(freq, seconds, amp, rate);

            if (write_wav("input.wav", data, rate))
                cout << "Saved: input.wav\n";
        }

        else if (choice == 2) {
            string filename;
            double factor;

            cout << "Input file: ";
            cin >> filename;

            if (!read_wav(filename, data, rate))
                continue;

            cout << "Volume factor: ";
            cin >> factor;

            if (!cin)
                break;

            if (factor < 0 || factor > 10) {
                cout << "Invalid factor\n";
                continue;
            }

            change_volume(data, factor);

            if (write_wav("volume.wav", data, rate))
                cout << "Saved: volume.wav\n";
        }

        else if (choice == 3) {
            string filename;
            double seconds;

            cout << "Input file: ";
            cin >> filename;

            if (!read_wav(filename, data, rate))
                continue;

            cout << "Fade duration (seconds): ";
            cin >> seconds;

            if (!cin)
                break;

            if (seconds < 0) {
                cout << "Invalid duration\n";
                continue;
            }

            double duration = min(
                seconds, data.size() / (2.0 * rate));

            apply_fade(data,
                       static_cast<size_t>(seconds == 0
                           ? 0 : duration * rate));

            if (write_wav("output.wav", data, rate))
                cout << "Saved: output.wav\n";
        }

        else {
            cout << "Invalid choice\n";
        }
    }

    return 0;
}
