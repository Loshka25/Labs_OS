#define _DEFAULT_SOURCE
#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <filesystem>
#include <cstdlib>
#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>

namespace fs = std::filesystem;

static std::string g_temp_dir;
static pid_t g_child = 0;
static volatile sig_atomic_t g_sig = 0;

static void handler(int) { g_sig = 1; }

static void cleanup() {
    if (g_child > 0) { kill(g_child, SIGKILL); waitpid(g_child, nullptr, WNOHANG); }
    if (!g_temp_dir.empty()) { std::error_code e; fs::remove_all(g_temp_dir, e); }
}

static std::string find_output(const std::string& p) {
    std::ifstream in(p); std::string line;
    while (std::getline(in, line)) {
        auto pos = line.find("Output:");
        if (pos != std::string::npos) {
            std::string s = line.substr(pos + 7);
            auto a = s.find_first_not_of(" \t\r\n");
            auto b = s.find_last_not_of(" \t\r\n");
            if (a != std::string::npos) return s.substr(a, b - a + 1);
        }
    }
    return "";
}

int main(int argc, char** argv) {
    if (argc != 2) { std::cerr << "usage: " << argv[0] << " <src>\n"; return 1; }

    std::string src = fs::absolute(argv[1]).string();
    std::string dir = fs::path(src).parent_path().string();
    if (!fs::exists(src)) { std::cerr << "Error: source not found\n"; return 2; }

    std::string out = find_output(src);
    if (out.empty()) { std::cerr << "Error: no Output: comment\n"; return 3; }
    if (out.find('/') != std::string::npos || out == "." || out == "..") {
        std::cerr << "Error: bad output name\n"; return 3;
    }

    char tmpl[] = "/tmp/build_XXXXXX";
    if (!mkdtemp(tmpl)) { std::cerr << "Error: mkdtemp\n"; return 4; }
    g_temp_dir = tmpl;
    std::atexit(cleanup);

    struct sigaction sa {}; sa.sa_handler = handler; sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, nullptr); sigaction(SIGTERM, &sa, nullptr);

    std::string ext = fs::path(src).extension().string();
    std::string cc;
    if (ext == ".c") cc = "cc";
    else if (ext == ".cpp" || ext == ".cc" || ext == ".cxx") cc = "c++";
    else if (ext == ".tex") cc = "pdflatex";
    else { std::cerr << "Error: unsupported type\n"; return 5; }

    g_child = fork();
    if (g_child < 0) { std::cerr << "Error: fork\n"; return 6; }
    if (g_child == 0) {
        if (chdir(g_temp_dir.c_str()) != 0) _exit(1);
        std::vector<char*> args;
        args.push_back(const_cast<char*>(cc.c_str()));
        if (cc == "pdflatex") {
            args.push_back(const_cast<char*>("-interaction=nonstopmode"));
            args.push_back(const_cast<char*>("-jobname=result"));
        }
        else {
            args.push_back(const_cast<char*>("-o"));
            args.push_back(const_cast<char*>("result"));
        }
        args.push_back(const_cast<char*>(src.c_str()));
        args.push_back(nullptr);
        execvp(cc.c_str(), args.data());
        _exit(127);
    }

    int st; waitpid(g_child, &st, 0); g_child = 0;
    if (g_sig) { std::cerr << "interrupted\n"; return 7; }
    if (!WIFEXITED(st) || WEXITSTATUS(st) != 0) { std::cerr << "Error: compile failed\n"; return 8; }

    std::string tmp_out = g_temp_dir + "/result";
    if (cc == "pdflatex") { tmp_out += ".pdf"; if (out.find(".pdf") == std::string::npos) out += ".pdf"; }

    std::string dest = dir + "/" + out;
    if (!fs::exists(tmp_out)) { std::cerr << "Error: no output produced\n"; return 8; }

    std::error_code e;
    fs::copy_file(tmp_out, dest, fs::copy_options::overwrite_existing, e);
    if (e) { std::cerr << "Error: copy failed: " << e.message() << "\n"; return 9; }

    std::cout << "built: " << dest << "\n";
    return 0;
}
