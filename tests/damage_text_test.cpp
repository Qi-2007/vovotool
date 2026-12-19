#include <cassert>
#include <cstdio>
#include "module.cpp"

namespace {
int shown;
void record(void* self,int element,int style,int type,float amount,void* text,damageText::Vector3 position,
            void* entity,int reaction,bool flagA,float paramA,bool flagB,bool flagC,float paramB){
    assert(self==(void*)1&&element==4&&style==2&&type==3&&amount==1234.5f);
    assert(text==(void*)2&&position.x==-1.f&&position.y==2.f&&position.z==3.f);
    assert(entity==(void*)3&&reaction==7&&flagA&&paramA==0.5f&&!flagB&&flagC&&paramB==1.5f);
    ++shown;
}
void draw(){
    damageText::showOne((void*)1,4,2,3,1234.5f,(void*)2,{-1.f,2.f,3.f},(void*)3,7,true,0.5f,false,true,1.5f);
}
}

int main(){
    damageText::original=record;
    damageText::status=1;
    draw();
    assert(shown==1);
    Java_com_qi_vovotool_NativeBridge_configureDamageText(nullptr,nullptr,JNI_TRUE);
    draw();
    assert(shown==1);
    for(int state:{0,-1,-2}){
        damageText::status=state;
        int before=shown;
        draw();
        assert(shown==before+1);
    }
    damageText::status=1;
    Java_com_qi_vovotool_NativeBridge_configureDamageText(nullptr,nullptr,JNI_FALSE);
    draw();
    assert(shown==5);
    puts("PASS: damage text default, live hide/restore, failure fallback and ARM64 argument forwarding");
}
