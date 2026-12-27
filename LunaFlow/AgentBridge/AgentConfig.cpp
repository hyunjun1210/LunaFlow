#include "AgentBridge/AgentConfig.h"
#include <windows.h>
#include <wincred.h>
#include <algorithm>
#include <cctype>
#include <stdexcept>

namespace LunaFlow {
namespace {
constexpr wchar_t CredentialName[]=L"LunaFlow/ModelConnection/v1";
constexpr ProviderInfo Providers[]={
    {"openai","OpenAI","api.openai.com","/v1/chat/completions","gpt-5.4-mini",443},
    {"anthropic","Anthropic","api.anthropic.com","/v1/messages","claude-haiku-5-5",443},
    {"gemini","Google Gemini","generativelanguage.googleapis.com","/v1beta/openai/chat/completions","gemini-helium",443},
    {"openrouter","OpenRouter","openrouter.ai","/api/v1/chat/completions","openai/gpt-5.4-mini",443},
    {"ollama","Ollama","127.0.0.1","/v1/chat/completions","",11434},
    {"lmstudio","LM Studio","127.0.0.1","/v1/chat/completions","",1234}
};
static_assert(std::size(Providers)==static_cast<size_t>(ProviderId::Count));
}
const ProviderInfo& Provider(ProviderId id){
    if(static_cast<size_t>(id)>=std::size(Providers))throw std::runtime_error("Unknown model provider.");
    return Providers[static_cast<size_t>(id)];
}
std::filesystem::path AgentExecutable(){
    wchar_t exe[32768]{};
    const auto size=GetModuleFileNameW(nullptr,exe,32768);
    if(!size||size>=32768)throw std::runtime_error("Cannot locate the application folder.");
    return std::filesystem::path(exe).parent_path()/L"LunaFlowAgent.exe";
}
void EraseString(std::string& s){
    if(!s.empty())SecureZeroMemory(s.data(),s.size());
    s.clear();
}
void ModelConnection::ForgetKey(){EraseString(apiKey);}
void ModelConnection::Validate(bool listModels) const{
    const auto& p=Provider(provider);
    if(p.Local()){
        if(port<1||port>65535)throw std::runtime_error("Local port must be between 1 and 65535.");
        if(!apiKey.empty())throw std::runtime_error("Local connections never send API keys.");
        auto lower=model;
        std::transform(lower.begin(),lower.end(),lower.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});
        if(provider==ProviderId::Ollama&&(lower.find(":cloud")!=std::string::npos||lower.find("-cloud")!=std::string::npos))
            throw std::runtime_error("Choose a locally installed Ollama model.");
    }else{
        if(port!=443||listModels)throw std::runtime_error("Invalid provider configuration.");
        if(apiKey.empty()||apiKey.size()>1024||!std::all_of(apiKey.begin(),apiKey.end(),[](unsigned char c){return c>=33&&c<=126;}))
            throw std::runtime_error("Enter the provider's API key without spaces.");
    }
    if(!listModels){
        if(model.empty()||model.size()>200||std::any_of(model.begin(),model.end(),[](unsigned char c){return c<33||c==127;}))
            throw std::runtime_error("Enter a model ID without spaces.");
        if(model.rfind("sk-",0)==0||model.rfind("AIza",0)==0||(!apiKey.empty()&&model==apiKey))
            throw std::runtime_error("Enter a model ID in Model and a key only in API key.");
    }
}
Json PrivateConnection(const ModelConnection& c){
    return {{"provider",Provider(c.provider).id},{"model",c.model},{"port",c.port},{"key",c.apiKey}};
}
ModelConnection ParseConnection(const Json& j){
    const auto name=j.at("provider").get<std::string>();
    const auto* info=std::find_if(std::begin(Providers),std::end(Providers),[&](const ProviderInfo& p){return p.id==name;});
    if(info==std::end(Providers))throw std::runtime_error("Unknown provider.");
    ModelConnection c;c.provider=static_cast<ProviderId>(info-Providers);
    c.model=j.at("model").get<std::string>();c.port=j.at("port").get<int>();c.apiKey=j.at("key").get<std::string>();
    return c;
}
void ForgetConnection(){
    if(!CredDeleteW(CredentialName,CRED_TYPE_GENERIC,0)&&GetLastError()!=ERROR_NOT_FOUND)
        throw std::runtime_error("Cannot remove the saved LunaFlow entry in Windows Credential Manager.");
}
void SaveConnection(const ModelConnection& c){
    c.Validate();
    if(!c.remember){ForgetConnection();return;}
    auto blob=PrivateConnection(c).dump();
    CREDENTIALW entry{};entry.Type=CRED_TYPE_GENERIC;entry.Persist=CRED_PERSIST_LOCAL_MACHINE;
    entry.TargetName=const_cast<wchar_t*>(CredentialName);entry.UserName=const_cast<wchar_t*>(L"LunaFlow");
    entry.CredentialBlob=reinterpret_cast<LPBYTE>(blob.data());entry.CredentialBlobSize=static_cast<DWORD>(blob.size());
    const bool stored=blob.size()<=CRED_MAX_CREDENTIAL_BLOB_SIZE&&CredWriteW(&entry,0)!=FALSE;
    EraseString(blob);
    if(!stored)throw std::runtime_error("Windows could not save this connection. Uncheck Remember and use it for this session.");
}
ModelConnection LoadConnection(){
    PCREDENTIALW entry=nullptr;
    if(!CredReadW(CredentialName,CRED_TYPE_GENERIC,0,&entry))return {};
    ModelConnection result;
    try{
        if(entry->CredentialBlob&&entry->CredentialBlobSize>0&&entry->CredentialBlobSize<=CRED_MAX_CREDENTIAL_BLOB_SIZE){
            auto c=ParseConnection(Json::parse(entry->CredentialBlob,entry->CredentialBlob+entry->CredentialBlobSize));
            c.Validate();c.remember=true;result=std::move(c);
        }
    }catch(const std::exception&){ /* A malformed entry must not prevent an offline launch. */ }
    if(entry->CredentialBlob)SecureZeroMemory(entry->CredentialBlob,entry->CredentialBlobSize);
    CredFree(entry);return result;
}
}
