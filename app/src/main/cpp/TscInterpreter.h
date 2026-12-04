#pragma once
#include <string>
#include <vector>
#include <unordered_map>
#include <functional>

class TscInterpreter {
public:
    using CommandHandler = std::function<void(const std::vector<std::string>& args)>;
    TscInterpreter(const std::string& baseDir);
    void RegisterCommand(const std::string& name, CommandHandler handler);
    bool ExecuteFile(const std::string& relativePath);

private:
    std::string m_baseDir;
    std::unordered_map<std::string, CommandHandler> m_commands;
    std::vector<std::string> TokenizeLine(const std::string& line);
};
