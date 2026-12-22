#pragma once

namespace gameNotice {
// Android supplies a copy of the text. Create managed strings only on the UI manager tick.
constexpr size_t maxLength=256;
std::atomic<bool> verified{false},pending{false};
std::mutex mutex;
std::u16string text;
uint64_t sequence=0,current=0;
int64_t deadline=0;

uint64_t enqueue(std::u16string message){
    if(!verified||!windowFocused||message.empty()||message.size()>maxLength||
       message.find(u'\0')!=std::u16string::npos)return 0;
    std::lock_guard<std::mutex> guard(mutex);
    if(current||!windowFocused)return 0;
    text=std::move(message);
    deadline=nowMs()+1000;
    current=++sequence;
    pending=true;
    return current;
}

// The tick and the Android fallback compete for the same ticket. Only one can display it.
bool take(uint64_t ticket){
    std::lock_guard<std::mutex> guard(mutex);
    if(!ticket||current!=ticket)return false;
    current=0;
    pending=false;
    text.clear();
    return true;
}

void cancel(){
    std::lock_guard<std::mutex> guard(mutex);
    current=0;
    pending=false;
    text.clear();
}

void update(P b){
    if(!pending||!windowFocused||!topUiContext())return;
    std::u16string message;
    uint64_t ticket;
    {
        std::lock_guard<std::mutex> guard(mutex);
        if(!pending)return;
        pending=false;
        if(nowMs()>=deadline)return;
        ticket=current;
        message=std::move(text);
    }
    using MakeString=void*(*)(void*,const char16_t*,void*);
    using ShowMessage=void(*)(void*,void*);
    auto makeString=reinterpret_cast<MakeString>(b+profile::active->stringFromUtf16);
    auto show=reinterpret_cast<ShowMessage>(b+profile::active->actorShowMessage);
    void* content=makeString(nullptr,message.c_str(),nullptr);
    if(content&&windowFocused&&take(ticket)){
        show(content,nullptr);
        log("Dispatched in-game notice via ActorUtils.ShowMessage");
    }
}
}
