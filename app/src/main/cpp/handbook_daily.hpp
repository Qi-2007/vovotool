#pragma once
// Only the guild navigation action on the Commissions tab. BtnReceive_Event
// is a different delegate shared with attendance rewards and must stay intact.
std::atomic<bool> handbookDailyReady{false};
std::atomic<bool> handbookCloseVerified{false};
void(*originalHandbookGuild)(void*,void*)=nullptr;

// Owned by the game thread. Never call through a saved UI pointer: match it
// against the current stack and the Unity object before using the live page.
struct HandbookClaim {
    P context=0,page=0,nativePage=0;
    int64_t deadline=0;
};
HandbookClaim handbookClaim;

bool isDailyHandbook(P context){
    if(!context||!classIs(context,gameClasses().handbook)||context!=topUiContext())return false;
    const P page=read<P>(context+offsets().pageComponent);
    return page&&page==read<P>(context+offsets().handbookPage)&&classIs(page,"MonoAdventureHandbookPage");
}
void handbookGuildHook(void* self,void* method){
    const P b=base.load();
    if(!b||!handbookDailyReady||!dailyVerified||!dailyEnabled||!windowFocused||
       stage<2||!isDailyHandbook((P)self)){
        originalHandbookGuild(self,method);
        return;
    }
    // Unity dispatches this action on the game thread. Do not queue a keyboard
    // action: it requires the world HUD and would run after the book closes.
    if(!beginDaily())return;
    const P page=read<P>((P)self+offsets().pageComponent);
    const P nativePage=read<P>(page+offsets().nativeObject);
    handbookClaim={};
    invokeDaily(b,nowMs(),true);
    if(dailyAwaitUntil&&nativePage&&handbookCloseVerified)
        handbookClaim={(P)self,page,nativePage,dailyAwaitUntil};
}

void updateHandbookClose(P b){
    if(!handbookClaim.context)return;
    const auto claim=handbookClaim;
    const int status=dailyStatus.load();
    if(!dailyEnabled||!windowFocused||!handbookCloseVerified||nowMs()>claim.deadline||
       (status!=2&&status!=3)){
        handbookClaim={};return;
    }
    const auto& l=offsets();
    const P top=topUiContext();
    // The original callback may ask to spend encounter points. Allow that
    // dialog to dismiss itself, but abandon the close on unrelated navigation.
    const bool confirming=top&&top!=claim.context&&
        classIs(read<P>(top+l.pageComponent),"MonoTakeDailyConfirmDialog");
    const P book=confirming?topUiContext(nullptr,1):top;
    if(book!=claim.context||read<P>(book+l.pageComponent)!=claim.page||
       read<P>(claim.page+l.nativeObject)!=claim.nativePage){
        handbookClaim={};return;
    }
    if(status!=3||confirming)return;

    // Consume before ClosePage can re-enter the UI. Call only the verified
    // virtual action bound to the handbook's own return button.
    handbookClaim={};
    if(!isDailyHandbook(book))return;
    const P slot=read<P>(book)+l.handbookReturnSlot;
    const P close=b+profile::active->handbookClosePage;
    const P method=read<P>(slot+sizeof(P));
    if(!method||read<P>(slot)!=close)return;
    using ClosePage=void(*)(void*,void*);
    reinterpret_cast<ClosePage>(close)((void*)book,(void*)method);
    log("Closed the originating handbook after daily reward confirmation");
}
void installHandbookDaily(P address){
    handbookDailyReady=false;
    handbookCloseVerified=pinsMatch(address,profile::active->handbookClosePins);
    if(!dailyVerified||!pinsMatch(address,profile::active->handbookDailyPins))return;
    if(hookFunction((void*)(address+profile::active->handbookGotoGuild),
                    (void*)handbookGuildHook,(void**)&originalHandbookGuild)==0){
        handbookDailyReady=true;
        log("Handbook guild reward action ready");
    }
}
