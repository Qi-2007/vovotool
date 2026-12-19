#pragma once
// Reuse the original dialogue callback; it owns eligibility, confirmation and sending.
std::atomic<bool> dailyEnabled{false},dailyPending{false},dailyKeyHeld{false},dailyBusy{false};
std::atomic<int> dailyStatus{0};
std::atomic<unsigned long> dailyRequests{0},dailyCalls{0},dailyConfirmed{0},dailyRejected{0};
std::atomic<int64_t> dailyRequestedAt{0};
int64_t dailyLastCall=0,dailyAwaitUntil=0;
P dailyAwaitObject=0;
P dailyModule(P b){
    const P object=read<P>(read<P>(b+profile::active->singletonRoot)+offsets().rootDaily);
    return classIs(object,gameClasses().daily)?object:0;
}
bool dailyRewardTaken(P b,P object){
    return reinterpret_cast<bool(*)(void*,void*)>(b+profile::active->dailyRewardTaken)(reinterpret_cast<void*>(object),nullptr);
}
void rejectDaily(int status){dailyStatus=status;dailyRejected++;dailyBusy=false;}
bool beginDaily(){
    dailyRequests++;
    if(dailyBusy.exchange(true)){dailyRejected++;return false;}
    return true;
}
void requestDaily(){
    if(!beginDaily())return;
    dailyRequestedAt=nowMs();dailyStatus=1;dailyPending=true;
}
void invokeDaily(P b,int64_t now,bool fromHandbook){
    if(dailyLastCall&&now-dailyLastCall<2000){rejectDaily(-4);return;}
    const P object=dailyModule(b);
    if(!object){rejectDaily(-2);return;}
    if(dailyRewardTaken(b,object)){dailyStatus=4;dailyBusy=false;return;}
    if(fromHandbook){
        // Same check as the handbook's guild reward indicator. This includes
        // rewards that require the game's encounter point confirmation.
        using Ready=bool(*)(void*,void*);
        auto ready=reinterpret_cast<Ready>(b+profile::active->handbookDailyReady);
        if(!ready((void*)object,nullptr)){rejectDaily(-5);return;}
    }
    dailyLastCall=now;dailyCalls++;dailyStatus=2;dailyAwaitObject=object;dailyAwaitUntil=now+30000;
    using Callback=bool(*)(void*,int,void*);
    reinterpret_cast<Callback>(b+profile::active->dailyClaimCallback)(reinterpret_cast<void*>(object),0,nullptr);
    log("Original daily dialogue callback invoked once; awaiting confirmation or server feedback");
}
void updateDaily(P b){
    if(!dailyEnabled){dailyPending=false;dailyBusy=false;dailyAwaitUntil=0;dailyAwaitObject=0;dailyStatus=0;return;}
    if(dailyAwaitUntil){
        const P object=dailyModule(b);
        if(!object||object!=dailyAwaitObject){dailyAwaitUntil=0;dailyAwaitObject=0;rejectDaily(-2);}
        else if(dailyRewardTaken(b,object)){
            dailyAwaitUntil=0;dailyAwaitObject=0;dailyBusy=false;dailyStatus=3;dailyConfirmed++;
            log("Daily reward state confirmed after original callback");
        }else if(nowMs()>dailyAwaitUntil){dailyAwaitUntil=0;dailyAwaitObject=0;rejectDaily(-3);}
    }
    if(!dailyPending.exchange(false))return;
    if(!enabled){dailyBusy=false;dailyStatus=0;return;}
    const int64_t now=nowMs();
    if(!windowFocused||stage!=2||cursor!=-1||now-dailyRequestedAt.load()>1500||
       !contextPageIs(topUiContext(),u"InLevelMainPage")){
        rejectDaily(-1);return;
    }
    invokeDaily(b,now,false);
}
