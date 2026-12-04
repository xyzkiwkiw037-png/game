#include "TscInterpreter.h"
#include <fstream>
#include <sstream>
#include <android/log.h>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "TS3Native", __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, "TS3Native", __VA_ARGS__)

TscInterpreter::TscInterpreter(const std::string& baseDir) : m_baseDir(baseDir) {
    RegisterCommand("SetJob", [](const auto& args) {
        if (!args.empty()) LOGI("Engine Job: %s", args[0].c_str());
    });
    RegisterCommand("BSource", [this](const auto& args) {
        if (!args.empty()) ExecuteFile(args[0]);
    });
    RegisterCommand("LoadINPUT", [](const auto&) {});
    RegisterCommand("SetLanguageAuto", [](const auto&) {});
    RegisterCommand("InitLanguageMC", [](const auto&) {});
    RegisterCommand("InitEnumFiles", [](const auto&) {});
}

void TscInterpreter::RegisterCommand(const std::string& name, CommandHandler handler) {
    m_commands[name] = std::move(handler);
}

std::vector<std::string> TscInterpreter::TokenizeLine(const std::string& line) {
    std::vector<std::string> tokens;
    std::istringstream stream(line);
    std::string token;
    while (stream >> token) tokens.push_back(token);
    return tokens;
}

bool TscInterpreter::ExecuteFile(const std::string& relativePath) {
    std::ifstream file(m_baseDir + "/" + relativePath);
    if (!file.is_open()) return false;

    std::string line;
    while (std::getline(file, line)) {
        size_t start = line.find_first_not_of(" \t\r\n");
        if (start == std::string::npos) continue;
        line = line.substr(start);
        if (line.rfind("//", 0) == 0) continue;

        auto tokens = TokenizeLine(line);
        if (tokens.empty()) continue;

        auto it = m_commands.find(tokens[0]);
        if (it != m_commands.end()) {
            std::vector<std::string> args(tokens.begin() + 1, tokens.end());
            it->second(args);
        }
    }
    return true;
}
