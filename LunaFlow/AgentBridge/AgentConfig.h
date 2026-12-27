#pragma once
#include "Core/Serialization.h"
#include <filesystem>
#include <string>
#include <string_view>

namespace LunaFlow {
enum class ProviderId { OpenAI, Anthropic, Gemini, OpenRouter, Ollama, LMStudio, Count };
struct ProviderInfo {
    const char* id;
    const char* name;
    const char* host;
    const char* path;
    const char* suggestedModel;
    int port;
    bool Local() const { return port!=443; }
};
const ProviderInfo& Provider(ProviderId);
std::filesystem::path AgentExecutable();
struct ModelConnection {
    ProviderId provider=ProviderId::OpenAI;
    std::string model,apiKey;
    int port=443;
    bool remember=false;
    void Validate(bool listModels=false) const;
    void ForgetKey();
};
// Only for the private parent/child pipe and Windows Credential Manager.
// Never put this object in a project, editor preferences, logs or MCP results.
Json PrivateConnection(const ModelConnection&);
ModelConnection ParseConnection(const Json&);
void SaveConnection(const ModelConnection&);
ModelConnection LoadConnection();
void ForgetConnection();
void EraseString(std::string& value);
}
