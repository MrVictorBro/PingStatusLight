#include "Diagnostics.h"
namespace {
constexpr uint32_t MAGIC = 0x50534C38;
constexpr uint32_t RTC_OFFSET = 64;
struct BootRecord { uint32_t magic, count, inverse; };
uint32_t count=0, lowHeap=0, lastMs=0;
uint64_t uptimeMs=0;
bool rtcOk=false;
}
void Diagnostics::begin(){
    BootRecord record{};
    if(ESP.rtcUserMemoryRead(RTC_OFFSET,reinterpret_cast<uint32_t*>(&record),sizeof(record)) &&
       record.magic==MAGIC && record.inverse==~record.count)count=record.count;
    ++count;
    record={MAGIC,count,~count};
    rtcOk=ESP.rtcUserMemoryWrite(RTC_OFFSET,reinterpret_cast<uint32_t*>(&record),sizeof(record));
    lowHeap=ESP.getFreeHeap();lastMs=millis();uptimeMs=lastMs;
}
void Diagnostics::tick(){
    const uint32_t now=millis();uptimeMs+=uint32_t(now-lastMs);lastMs=now;
    const uint32_t heap=ESP.getFreeHeap();if(heap<lowHeap)lowHeap=heap;
}
uint32_t Diagnostics::uptimeSeconds(){return uptimeMs/1000;}
uint32_t Diagnostics::boots(){return count;}
uint32_t Diagnostics::minHeap(){return lowHeap;}
bool Diagnostics::rtcAvailable(){return rtcOk;}
