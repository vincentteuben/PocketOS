#include "pocketos/internal.h"
namespace pocketos {
void core_log(PocketOS&os,LogLevel level,const char*source,const char*fmt,...){auto*s=S(&os);uint32_t seq=++s->log_write_seq;LogRecord&r=s->logs[(seq-1)%24];r.seq=seq;r.ms=os.clock_millis();r.level=level;str_copy(r.source,sizeof(r.source),source?source:"CORE");va_list ap;va_start(ap,fmt);vsnprintf(r.message,sizeof(r.message),fmt,ap);va_end(ap);}
}
void PocketOS::log_info(const char*s,const char*m){pocketos::core_log(*this,pocketos::LogLevel::Info,s,"%s",m?m:"");}
