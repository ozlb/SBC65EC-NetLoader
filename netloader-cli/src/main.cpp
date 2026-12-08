// SBC65EC HW2.11 / BLN1.0 uploader. C++17, standard library + native UDP only.
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <conio.h>
#include <io.h>
#else
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <termios.h>
#include <unistd.h>
#endif
#include <algorithm>
#include <array>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace {
using Byte = std::uint8_t;
using Packet = std::array<Byte, 256>;
using Clock = std::chrono::steady_clock;
constexpr std::uint32_t appBegin = 0x800, appEnd = 0x18000;
volatile std::sig_atomic_t interrupted = 0;
bool eraseStarted = false;
// Set a flag only: socket cleanup and logging are not signal-safe.
// Notes: [Failure and recovery](../PROTOCOL.md#failure-and-recovery).
void signalHandler(int) { interrupted = 1; }
// Stop at bounded wait/transaction boundaries without sending finish/reset.
// Notes: [Failure and recovery](../PROTOCOL.md#failure-and-recovery).
void checkStop() { if (interrupted) throw std::runtime_error("Interrupted"); }
// Keep validation active in Release builds; assertions could be compiled out.
// Notes: [HEX validation](../PROTOCOL.md#intel-hex-validation).
void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}
// Parse a complete bounded decimal CLI argument; reject trailing characters.
// Notes: [Command-line interface](../README.md#command-line-interface).
int number(const std::string& text, int low, int high) {
    std::size_t end = 0;
    int value = std::stoi(text, &end);
    require(end == text.size() && value >= low && value <= high, "Numeric option out of range");
    return value;
}
struct Config {
    std::string command, file, host, packets, user = "admin";
    std::string passwordEnv = "SBC_NETLOADER_PASSWORD";
    int port = 54211, resetPort = 54123, timeoutMs = 1500, attempts = 3, waitSeconds = 20;
    bool reset = false;
};
// Describe offline planning and the two explicitly selected network operations.
// Notes: [Command-line interface](../README.md#command-line-interface).
void help() {
    std::cout << "sbc-netloader (SBC65EC HW2.11, BLN1.0)\n"
              << "  sbc-netloader plan FILE.hex [--packets FILE.bin]   (offline)\n"
              << "  sbc-netloader probe --host IPV4 [--reset]\n"
              << "  sbc-netloader flash FILE.hex --host IPV4 [--reset]\n"
              << "Options: --port 54211 --reset-port 54123 --timeout-ms 1500\n"
              << "         --attempts 3 --wait-seconds 20 --user admin\n"
              << "         --password-env SBC_NETLOADER_PASSWORD\n"
              << "--reset sends one application reset; otherwise enter BLN manually.\n"
              << "Reset password: named environment variable or hidden terminal prompt.\n"
              << "flash erases the entire application region; configuration/EEPROM are excluded.\n";
}
// Parse options without creating sockets; reject network options in offline mode.
// Notes: [Command-line interface](../README.md#command-line-interface).
Config parse(int argc, char** argv) {
    require(argc >= 2, "Choose plan, probe or flash; use --help");
    Config c;
    c.command = argv[1];
    require(c.command == "plan" || c.command == "probe" || c.command == "flash", "Unknown command");
    int i = 2;
    if (c.command != "probe") {
        require(i < argc && std::string(argv[i]).rfind("--", 0) != 0, "HEX filename required");
        c.file = argv[i++];
    }
    for (; i < argc; ++i) {
        std::string key = argv[i];
        if (key == "--reset") { c.reset = true; continue; }
        require(i + 1 < argc, "Missing option value: " + key);
        std::string value = argv[++i];
        if (key == "--host") c.host = value;
        else if (key == "--port") c.port = number(value, 1, 65535);
        else if (key == "--reset-port") c.resetPort = number(value, 1, 65535);
        else if (key == "--timeout-ms") c.timeoutMs = number(value, 50, 30000);
        else if (key == "--attempts") c.attempts = number(value, 1, 10);
        else if (key == "--wait-seconds") c.waitSeconds = number(value, 1, 300);
        else if (key == "--user") c.user = value;
        else if (key == "--password-env") c.passwordEnv = value;
        else if (key == "--packets") c.packets = value;
        else throw std::runtime_error("Unknown option: " + key);
    }
    require(c.command != "plan" || (!c.reset && c.host.empty()), "plan is offline; host/reset not accepted");
    require(c.command == "plan" || !c.host.empty(), "--host numeric IPv4 required");
    require(c.command == "plan" || c.packets.empty(), "--packets is only valid for plan");
    return c;
}
struct Image {
    std::map<std::uint32_t, Byte> memory;
    std::vector<Byte> program;
};
// Decode one HEX digit without locale-dependent character classification.
// Notes: [HEX validation](../PROTOCOL.md#intel-hex-validation).
unsigned hexDigit(char ch) {
    if (ch >= '0' && ch <= '9') return unsigned(ch - '0');
    if (ch >= 'A' && ch <= 'F') return unsigned(ch - 'A') + 10;
    if (ch >= 'a' && ch <= 'f') return unsigned(ch - 'a') + 10;
    throw std::runtime_error("Non-hexadecimal character in HEX record");
}
// Validate the complete file before reset/erase; materialize FF-filled aligned data.
// Notes: [HEX validation](../PROTOCOL.md#intel-hex-validation).
Image loadHex(const std::string& filename) {
    std::ifstream input(filename);
    require(bool(input), "Cannot open HEX: " + filename);
    Image image;
    std::uint32_t base = 0;
    bool eof = false;
    std::string line;
    unsigned lineNumber = 0;
    while (std::getline(input, line)) {
        ++lineNumber;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        std::string where = " at HEX line " + std::to_string(lineNumber);
        require(!eof && line[0] == ':' && line.size() >= 11 && line.size() % 2 == 1, "Invalid record" + where);
        std::vector<Byte> record;
        for (std::size_t i = 1; i < line.size(); i += 2) {
            record.push_back(Byte((hexDigit(line[i]) << 4) | hexDigit(line[i + 1])));
        }
        unsigned sum = 0;
        for (Byte byte : record) sum += byte;
        require(record.size() == std::size_t(record[0]) + 5 && (sum & 255) == 0, "HEX checksum/length error" + where);
        unsigned count = record[0], address = (unsigned(record[1]) << 8) | record[2], type = record[3];
        if (type == 0) {
            std::uint64_t first = std::uint64_t(base) + address;
            require(count == 0 || (first >= appBegin && first + count <= appEnd),
                    "HEX contains bootloader/configuration/EEPROM or out-of-range data" + where);
            for (unsigned i = 0; i < count; ++i)
                require(image.memory.emplace(std::uint32_t(first + i), record[4 + i]).second, "Overlapping HEX data" + where);
        } else if (type == 1) {
            require(count == 0 && address == 0, "Invalid EOF" + where);
            eof = true;
        } else if (type == 2 || type == 4) {
            require(count == 2 && address == 0, "Invalid address record" + where);
            base = std::uint32_t((unsigned(record[4]) << 8) | record[5]) << (type == 2 ? 4 : 16);
        } else throw std::runtime_error("Unsupported HEX record type" + where);
    }
    require(input.eof() && eof && !image.memory.empty(), "Incomplete/empty HEX");
    for (unsigned i = 0; i < 4; ++i) require(image.memory.count(appBegin + i) != 0, "Missing application entry at 0x0800");
    const std::uint32_t end = (image.memory.rbegin()->first + 8u) & ~7u;
    image.program.assign(end - appBegin, 0xff);
    for (const std::map<std::uint32_t, Byte>::value_type& pair : image.memory)
        image.program[pair.first - appBegin] = pair.second;
    return image;
}
// Encode the captured 256-byte BLN frame and checksum all bytes, including padding.
// Notes: [Packet layout](../PROTOCOL.md#packet-layout).
Packet packet(Byte command, Byte length, std::uint32_t address, const Byte* data = nullptr) {
    Packet p{};
    p[0] = command; p[1] = length;
    p[2] = Byte(address >> 16); p[3] = Byte(address >> 8); p[4] = Byte(address);
    if (data) {
        require(length <= 248, "Packet data exceeds capacity");
        std::copy(data, data + length, p.begin() + 8);
    }
    unsigned sum = 0;
    for (Byte byte : p) sum += byte;
    p[6] = Byte(0u - sum);
    return p;
}
// Erase application flash only, reproducing the six captured erase requests.
// Notes: [Erase and program plan](../PROTOCOL.md#erase-and-program-plan).
std::vector<Packet> erasePlan() {
    std::vector<Packet> packets;
    // Observed BLN profile: 64-byte erase rows, count-minus-one, max 256 rows.
    // First request reaches 0x4000; subsequent requests erase 16 KiB each.
    for (std::uint32_t at = appBegin; at < appEnd;) {
        const std::uint32_t end = std::min(appEnd, (at + 0x4000u) & ~0x3fffu);
        packets.push_back(packet(4, Byte((end - at) / 64 - 1), at));
        at = end;
    }
    return packets;
}
// Split the aligned application span into at most 248 payload bytes per request.
// Notes: [Erase and program plan](../PROTOCOL.md#erase-and-program-plan).
std::vector<Packet> writePlan(const Image& image) {
    std::vector<Packet> packets;
    for (std::size_t at = 0; at < image.program.size(); at += 248) {
        const Byte n = Byte(std::min(std::size_t(248), image.program.size() - at));
        packets.push_back(packet(2, n, appBegin + std::uint32_t(at), image.program.data() + at));
    }
    return packets;
}
// Make the actual erased region and padded programming span visible before I/O.
// Notes: [Command-line interface](../README.md#command-line-interface).
void printPlan(const Image& image, const std::vector<Packet>& writes) {
    std::cout << "HEX data: " << image.memory.size() << " bytes; programmed span: " << image.program.size()
              << " bytes (gaps/alignment filled FF)\nApplication: 0x0800..0x" << std::hex
              << (appBegin + image.program.size() - 1) << std::dec
              << "; erase: entire 0x0800..0x17FFF\nErase requests: 6; program requests: " << writes.size()
              << "; configuration/internal EEPROM excluded\n";
}
#ifdef _WIN32
using Handle = SOCKET;
constexpr Handle invalid = INVALID_SOCKET;
// Close with the platform API; the same RAII wrapper owns sockets on both hosts.
// Notes: [Portable transport](../PROTOCOL.md#portable-transport).
void closeSocket(Handle fd) { closesocket(fd); }
struct Network {
    // Initialize Winsock before any UDP operation.
    Network() { WSADATA data{}; require(WSAStartup(MAKEWORD(2, 2), &data) == 0, "WSAStartup failed"); }
    // Release Winsock after socket destructors have run.
    ~Network() { WSACleanup(); }
};
#else
using Handle = int;
constexpr Handle invalid = -1;
// POSIX socket cleanup; see [Portable transport](../PROTOCOL.md#portable-transport).
void closeSocket(Handle fd) { close(fd); }
struct Network {};
#endif
// Own one UDP peer and reject packets from other endpoints through connected UDP.
// Notes: [Portable transport](../PROTOCOL.md#portable-transport).
class Udp {
public:
    // Validate numeric IPv4, then create and connect a single owned datagram socket.
    Udp(const std::string& host, int port) {
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(static_cast<std::uint16_t>(port));
        require(inet_pton(AF_INET, host.c_str(), &address.sin_addr) == 1, "Expected numeric IPv4");
        fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        require(fd != invalid, "UDP socket failed");
        if (connect(fd, reinterpret_cast<sockaddr*>(&address), sizeof address) != 0) {
            closeSocket(fd); fd = invalid;
            throw std::runtime_error("UDP connect failed");
        }
    }
    // Always close on success, exceptions or cancellation.
    ~Udp() { if (fd != invalid) closeSocket(fd); }
    Udp(const Udp&) = delete;
    Udp& operator=(const Udp&) = delete;
    // Send a complete datagram; UDP partial sends are not accepted as success.
    void sendBytes(const char* data, int length) {
        checkStop();
        require(send(fd, data, length, 0) == length, "UDP send failed");
    }
    // Poll in <=100 ms slices for cancellation and discard wrong-length datagrams.
    // Notes: [Acknowledgements](../PROTOCOL.md#acknowledgements-and-retries).
    bool receive(Packet& reply, Clock::time_point deadline) {
        while (Clock::now() < deadline) {
            checkStop();
            fd_set set;
            FD_ZERO(&set); FD_SET(fd, &set);
            const std::int64_t remaining = std::chrono::duration_cast<std::chrono::microseconds>(deadline - Clock::now()).count();
            timeval interval{0, static_cast<long>(std::max<std::int64_t>(1, std::min<std::int64_t>(100000, remaining)))};
#ifdef _WIN32
            int ready = select(0, &set, nullptr, nullptr, &interval);
#else
            int ready = select(fd + 1, &set, nullptr, nullptr, &interval);
#endif
            if (ready < 0) { checkStop(); return false; }
            if (ready == 0) continue;
            std::array<char, 512> bytes{};
            int n = int(recv(fd, bytes.data(), int(bytes.size()), 0));
            if (n < 0) return false; // Includes ICMP port-unreachable while application is running.
            if (n != 256) continue;
            std::copy(bytes.begin(), bytes.begin() + 256, reply.begin());
            return true;
        }
        return false;
    }
private:
    Handle fd = invalid;
};
// Correlate ACK metadata; captured reply tails are not reliable payload echoes.
// Notes: [Acknowledgements](../PROTOCOL.md#acknowledgements-and-retries).
bool matching(const Packet& request, const Packet& reply) {
    if (!std::equal(request.begin(), request.begin() + 6, reply.begin()) || reply[7] != 0) return false;
    if (request[0] != 1) return request[6] == reply[6];
    unsigned sum = 0;
    for (unsigned i = 0; i < 13; ++i) sum += reply[i];
    return (sum & 255) == 0;
}
// Retry this transaction only, with bounded attempts and a short linear backoff.
// Notes: [Acknowledgements](../PROTOCOL.md#acknowledgements-and-retries).
Packet exchange(Udp& udp, const Packet& request, int timeout, int attempts, const std::string& operation) {
    for (int attempt = 1; attempt <= attempts; ++attempt) {
        checkStop();
        std::cerr << operation << " attempt " << attempt << '/' << attempts << std::endl;
        bool sent = false;
        try {
            udp.sendBytes(reinterpret_cast<const char*>(request.data()), int(request.size()));
            sent = true;
        } catch (const std::runtime_error&) {
            checkStop();
            std::cerr << operation << " UDP send error" << std::endl;
        }
        const Clock::time_point deadline = Clock::now() + std::chrono::milliseconds(timeout);
        Packet reply{};
        while (sent && udp.receive(reply, deadline)) {
            if (matching(request, reply)) {
                std::cerr << operation << " acknowledged" << std::endl;
                return reply;
            }
        }
        std::cerr << operation << " no matching acknowledgement" << std::endl;
        if (attempt < attempts) std::this_thread::sleep_for(std::chrono::milliseconds(100 * attempt));
    }
    throw std::runtime_error(operation + " failed after bounded attempts");
}
// Prefer an environment secret; otherwise read from an interactive hidden prompt.
// Notes: [Application reset](../PROTOCOL.md#application-reset).
std::string readPassword(const std::string& variable) {
    if (const char* value = std::getenv(variable.c_str())) return value;
    std::cerr << "Application reset password: " << std::flush;
    std::string password;
#ifdef _WIN32
    require(_isatty(_fileno(stdin)) != 0, "Set the password environment variable for noninteractive reset");
    for (;;) {
        int c = _getch();
        if (c == '\r' || c == '\n') break;
        if (c == 3) throw std::runtime_error("Interrupted");
        if (c == 8) { if (!password.empty()) password.pop_back(); }
        else if (c >= 32 && c < 127 && password.size() < 128) password.push_back(char(c));
    }
#else
    termios original{};
    require(tcgetattr(STDIN_FILENO, &original) == 0, "Set the password environment variable for noninteractive reset");
    termios hidden = original;
    hidden.c_lflag &= static_cast<tcflag_t>(~ECHO);
    require(tcsetattr(STDIN_FILENO, TCSAFLUSH, &hidden) == 0, "Cannot hide terminal input");
    std::getline(std::cin, password);
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &original);
    checkStop();
#endif
    std::cerr << std::endl;
    return password;
}
// Send exactly one compatible application reset; discovery is a separate phase.
// Notes: [Application reset](../PROTOCOL.md#application-reset).
void applicationReset(const Config& c) {
    std::string password = readPassword(c.passwordEnv);
    require(!c.user.empty() && c.user.size() <= 32 && c.user.find_first_of(": \r\n\t") == std::string::npos, "Invalid reset username");
    require(!password.empty() && password.size() <= 128 && std::all_of(password.begin(), password.end(),
            [](unsigned char ch) { return ch >= 32 && ch < 127; }), "Invalid reset password");
    std::string text = c.user + ':' + password + " m=r";
    Udp reset(c.host, c.resetPort);
    reset.sendBytes(text.data(), int(text.size()));
    std::cerr << "Sent one application reset request; waiting for BLN" << std::endl;
}
// Wait for discovery within a deadline; refuse an unrecognized board before erase.
// Notes: [Board identity](../PROTOCOL.md#discovery-and-board-identity).
void discover(Udp& udp, const Config& c) {
    const Clock::time_point deadline = Clock::now() + std::chrono::seconds(c.waitSeconds);
    Packet request = packet(1, 5, 0), reply{};
    unsigned attempt = 0;
    while (Clock::now() < deadline) {
        checkStop();
        std::cerr << "Discovery attempt " << ++attempt << std::endl;
        bool sent = false;
        try {
            udp.sendBytes(reinterpret_cast<const char*>(request.data()), 256);
            sent = true;
        } catch (const std::runtime_error&) {
            checkStop();
            std::cerr << "Discovery UDP send error; retrying within deadline" << std::endl;
        }
        const Clock::time_point until = std::min(deadline, Clock::now() + std::chrono::milliseconds(500));
        while (sent && udp.receive(reply, until)) {
            if (!matching(request, reply)) continue;
            const std::array<Byte, 5> expected{{1, 2, 11, 1, 0}};
            require(std::equal(expected.begin(), expected.end(), reply.begin() + 8),
                    "Unsupported board/bootloader identity; expected SBC65EC HW2.11 BLN1.0");
            std::cout << "Found SBC65EC HW2.11 / BLN1.0" << std::endl;
            return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    throw std::runtime_error("Discovery timed out; enter bootloader manually or use --reset with compatible firmware");
}
} // namespace

// Validate -> plan -> optional reset -> identify -> erase -> program -> finish.
// Notes: [Command-line interface](../README.md#command-line-interface) and
// [Failure and recovery](../PROTOCOL.md#failure-and-recovery).
int main(int argc, char** argv) {
    std::signal(SIGINT, signalHandler);
    std::signal(SIGTERM, signalHandler);
    try {
        if (argc == 2 && (std::string(argv[1]) == "--help" || std::string(argv[1]) == "-h")) { help(); return 0; }
        Config c = parse(argc, argv);
        Image image;
        std::vector<Packet> writes;
        if (c.command != "probe") {
            image = loadHex(c.file); // Validate everything before creating sockets or resetting the board.
            writes = writePlan(image);
            printPlan(image, writes);
        }
        if (c.command == "plan") {
            if (!c.packets.empty()) {
                require(!std::ifstream(c.packets).good(), "Packet-plan output already exists; choose a new file");
                std::ofstream out(c.packets, std::ios::binary);
                require(bool(out), "Cannot open packet-plan output");
                for (const Packet& p : erasePlan()) out.write(reinterpret_cast<const char*>(p.data()), 256);
                for (const Packet& p : writes) out.write(reinterpret_cast<const char*>(p.data()), 256);
                const Packet finish = packet(6, 0, 0x13); // Captured BLN1.0 completion field.
                out.write(reinterpret_cast<const char*>(finish.data()), 256);
                require(bool(out), "Packet-plan write failed");
            }
            std::cout << "Offline plan only; no network traffic sent" << std::endl;
            return 0;
        }
        Network network;
        (void)network;
        if (c.reset) applicationReset(c);
        Udp udp(c.host, c.port);
        discover(udp, c);
        if (c.command == "probe") return 0;
        checkStop();
        std::cerr << "Erasing application 0x0800..0x17FFF" << std::endl;
        eraseStarted = true;
        unsigned block = 0;
        for (const Packet& p : erasePlan()) exchange(udp, p, c.timeoutMs, c.attempts, "Erase " + std::to_string(++block));
        block = 0;
        for (const Packet& p : writes) exchange(udp, p, c.timeoutMs, c.attempts,
                "Program " + std::to_string(++block) + '/' + std::to_string(writes.size()));
        exchange(udp, packet(6, 0, 0x13), c.timeoutMs, c.attempts, "Finish/reset");
        std::cout << "All writes acknowledged; finish acknowledged. No independent flash readback performed.\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "ERROR: " << e.what() << std::endl;
        if (eraseStarted) std::cerr << "Application may be incomplete. Recover through BLN; no automatic restart of the erase/program sequence.\n";
        return 1;
    }
}
