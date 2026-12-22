#include <atomic>
#include <cassert>
#include <cstdio>
#include <mutex>
#include <string>
#include "profile.hpp"

using P=uintptr_t;
std::atomic<bool> windowFocused{true};
P page=1;
int64_t clockMs=100;
int64_t nowMs(){return clockMs;}
P topUiContext(){return page;}
void log(const char*){}
#include "game_notice.hpp"

int calls=0;
bool fail=false;
uint64_t interrupt=0;
std::u16string content;
void* makeString(void* self,const char16_t* value,void* method){
    assert(!self&&!method);
    content=value;
    if(interrupt)assert(gameNotice::take(interrupt));
    return fail?nullptr:&content;
}
void show(void* value,void* method){
    assert(value==&content&&!method);
    ++calls;
    gameNotice::update(0); // Re-entering a tick must not show a second message.
}
void exercise(profile::Profile config){
    config.stringFromUtf16=(P)makeString;
    config.actorShowMessage=(P)show;
    profile::active=&config;
    calls=0;
    using namespace gameNotice;
    verified=false;
    assert(!enqueue(u"disabled"));
    verified=true;
    assert(!enqueue(u"")&&!enqueue(std::u16string(257,u'x'))&&!enqueue(std::u16string(u"a\0b",3)));
    windowFocused=false;assert(!enqueue(u"hidden"));windowFocused=true;

    const std::u16string msg=u"日委奖励已领取，无需重复提交";
    auto id=enqueue(msg);
    assert(id&&!enqueue(u"busy")&&!calls);
    update(0);update(0);
    assert(content==msg&&calls==1&&!take(id));
    page=0;
    auto next=enqueue(u"操作过快，请稍后再试");
    assert(next&&!take(id));
    update(0);assert(calls==1);
    page=1;update(0);
    assert(calls==2&&!take(next));

    id=enqueue(msg);clockMs+=1000;update(0);
    assert(take(id)&&!take(id)&&calls==2);
    id=enqueue(msg);assert(take(id));update(0);assert(calls==2);
    id=enqueue(msg);cancel();update(0);assert(!take(id)&&calls==2);
    fail=true;id=enqueue(msg);update(0);assert(take(id)&&calls==2);fail=false;
    interrupt=enqueue(msg);update(0);assert(calls==2&&!take(interrupt));interrupt=0;
}
int main(){
    exercise(profile::cn);exercise(profile::global);
    puts("PASS: native UI notice text, game-thread dispatch, focus, expiry, fallback and reentry");
}
