#include <cassert>
#include <cstdio>
#include <vector>
#include "module.cpp"

namespace {
P book,daily;
bool taken,eligible;
int navigations,claims,closed;
void* const metadata=(void*)0x1234;
void closeBook(void* self,void* method){
    assert((P)self==book&&method==metadata&&taken&&dailyStatus==3);
    assert(!handbookClaim.context);
    closed++;
}
void navigate(void* self,void* method){
    assert((P)self==book&&method==metadata);
    navigations++;
}
bool isTaken(void* object,void* method){
    assert((P)object==daily&&!method);
    return taken;
}
bool canClaim(void* object,void* method){
    assert((P)object==daily&&!method);
    return eligible;
}
bool claim(void* object,int index,void* method){
    assert((P)object==daily&&!index&&!method);
    claims++;
    return false; // Native callback return is not proof of a successful claim.
}
void exercise(profile::Profile config){
    profile::active=&config;
    const auto& l=config.layout;
    std::vector<unsigned char> memory(0x20000);
    const P b=(P)memory.data(),root=b+0x100;
    base=b;
    config.singletonRoot=8;
    config.dailyRewardTaken=(P)isTaken-b;
    config.handbookDailyReady=(P)canClaim-b;
    config.dailyClaimCallback=(P)claim-b;
    config.handbookClosePage=(P)closeBook-b;
    write<P>(b+8,root);
    P next=b+0x10000;
    auto object=[&](P slot,const char* name){
        P obj=next;next+=0x1000;
        if(slot)write<P>(slot,obj);
        write<P>(obj,obj+0x500);
        write<P>(obj+0x500+l.className,(P)name);
        return obj;
    };
    daily=object(root+l.rootDaily,config.classes.daily);
    manager=object(0,config.classes.manager);
    P stack=object(manager+l.managerStack,"Stack`1");
    P items=object(stack+l.stackItems,"Context[]");
    write<int>(stack+l.stackCount,1);
    write<int>(items+l.arrayLength,2);
    book=object(items+l.arrayData,config.classes.handbook);
    P page=object(book+l.pageComponent,"MonoAdventureHandbookPage");
    write<P>(book+l.handbookPage,page);
    write<P>(page+l.nativeObject,0x123);
    P slot=read<P>(book)+l.handbookReturnSlot;
    write<P>(slot,(P)closeBook);
    write<P>(slot+sizeof(P),(P)metadata);
    P dialog=object(items+l.arrayData+sizeof(P),"Context");
    object(dialog+l.pageComponent,"MonoTakeDailyConfirmDialog");
    handbookCloseVerified=true;handbookClaim={};closed=0;
    auto tick=[&](){updateDaily(b);updateHandbookClose(b);};
    originalHandbookGuild=navigate;
    auto click=[](){handbookGuildHook((void*)book,metadata);};
    dailyLastCall=0;dailyStatus=0;dailyRequests=0;dailyCalls=0;dailyConfirmed=0;
    dailyPending=false;dailyBusy=false;dailyAwaitUntil=0;dailyAwaitObject=0;
    dailyEnabled=false;dailyVerified=true;handbookDailyReady=true;windowFocused=true;
    enabled=false;stage=4;cursor=0;taken=false;eligible=true;navigations=claims=0;
    click();
    dailyEnabled=true;windowFocused=false;click();windowFocused=true;
    write<int>(stack+l.stackCount,0);click();write<int>(stack+l.stackCount,1);
    write<P>(book+l.handbookPage,0);click();write<P>(book+l.handbookPage,page);
    dailyVerified=false;click();dailyVerified=true;
    handbookDailyReady=false;click();handbookDailyReady=true;
    assert(navigations==6&&!claims&&!dailyRequests);
    eligible=false;click();tick();
    assert(dailyStatus==-5&&!dailyBusy&&!claims&&!handbookClaim.context);
    taken=true;click();tick();assert(dailyStatus==4&&!claims&&!closed);
    taken=false;eligible=true;click();tick();
    assert(claims==1&&dailyBusy&&dailyStatus==2&&!dailyPending&&handbookClaim.context==book);
    click();requestDaily();tick();
    assert(claims==1&&!dailyPending&&dailyBusy&&!closed);
    taken=true;tick();tick();
    assert(dailyStatus==3&&dailyConfirmed==1&&!dailyBusy&&closed==1);
    taken=false;click();assert(dailyStatus==-4&&claims==1);
    enabled=true;stage=2;dailyLastCall=0;
    requestDaily();click();updateDaily(b);
    assert(dailyStatus==-1&&claims==1&&!dailyBusy);
    click();assert(claims==2&&dailyBusy&&dailyStatus==2&&navigations==6);
    dailyEnabled=false;tick();click();
    assert(navigations==7&&!dailyBusy&&!dailyPending&&!handbookClaim.context);

    dailyEnabled=true;
    auto start=[&](){dailyLastCall=0;taken=false;click();tick();assert(dailyStatus==2);};
    start();
    write<int>(stack+l.stackCount,2);tick();
    taken=true;tick();assert(closed==1&&handbookClaim.context==book);
    write<int>(stack+l.stackCount,1);tick();tick();assert(closed==2);
    start();write<int>(stack+l.stackCount,0);tick();
    write<int>(stack+l.stackCount,1);taken=true;tick();assert(closed==2);
    start();write<P>(page+l.nativeObject,0x456);taken=true;tick();assert(closed==2);
    start();dailyAwaitUntil=nowMs()-1;tick();assert(dailyStatus==-3&&!handbookClaim.context);
    start();windowFocused=false;taken=true;tick();windowFocused=true;tick();assert(closed==2);
    start();write<P>(slot,0);taken=true;tick();write<P>(slot,(P)closeBook);tick();assert(closed==2);
    start();object(dialog+l.pageComponent,"MonoInLevelMapPage");
    write<int>(stack+l.stackCount,2);tick();write<int>(stack+l.stackCount,1);
    taken=true;tick();assert(closed==2);
    dailyLastCall=0;taken=false;assert(beginDaily());invokeDaily(b,nowMs(),false);
    taken=true;tick();assert(dailyStatus==3&&closed==2);
}
}
int main(){
    exercise(profile::cn);exercise(profile::global);
    puts("PASS: handbook action, touch/PC, confirmation dialog, close once on success, stale page and shortcut isolation");
}
