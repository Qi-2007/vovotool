#pragma once

void heartbeat(){
    const auto now=nowMs();if(now-lastProxy<100)return;lastProxy=now;
    std::lock_guard<std::mutex> guard(proxyMutex);
    if(udp<0||endpoint.sin_port==0)return;
    packet.sequence++;
    packet.enabled=enabled&&applied&&captureEnabled&&captured&&windowFocused&&cursor==-1?1:0;
    sendto(udp,&packet,sizeof(packet),MSG_DONTWAIT,reinterpret_cast<sockaddr*>(&endpoint),sizeof(endpoint));
}

void configureTouchpad(JNIEnv* env, jint port, jstring token, jfloat gain) {
    std::lock_guard<std::mutex> guard(proxyMutex);
    endpoint={};
    if(port<=0||port>65535||!token)return;
    const char* text=env->GetStringUTFChars(token,nullptr);
    if(std::strlen(text)==32){
        bool valid=true;
        for(unsigned n=0;n<16;n++){char piece[3]={text[n*2],text[n*2+1],0};char* end=nullptr;unsigned long value=std::strtoul(piece,&end,16);if(end!=piece+2){valid=false;break;}packet.token[n]=value;}
        if(valid){
            endpoint.sin_family=AF_INET;endpoint.sin_addr.s_addr=htonl(INADDR_LOOPBACK);endpoint.sin_port=htons(port);
            if(udp<0)udp=socket(AF_INET,SOCK_DGRAM|SOCK_CLOEXEC|SOCK_NONBLOCK,0);
            packet.gain=std::isfinite(gain)&&gain>=0.05f&&gain<=2?gain:0.25f;
        }
    }
    env->ReleaseStringUTFChars(token,text);
}
