// CHIPTUNE PIRATE RADIO -- socketpair laboratory only.
// Raw mode borrows Radio's byte contract, NOT the NEITH wire protocol.
#include "neith.h"
#include "radio.h"
#include <sys/socket.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

bool rx_neith_init(uint64_t);
void rx_neith_update(uint32_t);
bool rx_neith_receive(NeithPacket&);

namespace {
constexpr uint32_t source=0xDEADBEEF, destination=0xFFFFFFFF;
constexpr size_t samples=80, blocks=100;
constexpr uint32_t sample_rate=8000;
int fd[2]={-1,-1};
unsigned wire[2]={};

void require(bool ok,const char* message) {
    if (!ok) { std::fprintf(stderr,"FAIL: %s\n",message); std::exit(1); }
}
bool tx(int end,uint8_t byte) {
    if (::send(fd[end],&byte,1,MSG_DONTWAIT|MSG_NOSIGNAL)!=1) return false;
    ++wire[end];
    return true;
}
bool rx(int end,uint8_t& byte) {
    uint8_t b;
    if (::recv(fd[end],&b,1,MSG_DONTWAIT)!=1) return false;
    byte=b;
    return true;
}
void put32(uint8_t* p,uint32_t x) {
    for (unsigned i=0;i<4;++i) p[i]=uint8_t(x>>(8*i));
}
uint32_t get32(const uint8_t* p) {
    uint32_t x=0;
    for (unsigned i=0;i<4;++i) x|=uint32_t(p[i])<<(8*i);
    return x;
}

// Original deterministic two-voice square-wave riff; unsigned PCM8.
uint8_t note(size_t n) {
    const unsigned melody[]={262,330,392,523,392,330,294,196};
    unsigned f=melody[(n/1000)%8];
    int a=int((n*f*2/sample_rate)&1), b=int((n*131*2/sample_rate)&1);
    return uint8_t(128+(a?48:-48)+(b?22:-22));
}
struct Player {
    uint8_t audio[blocks*samples];
    bool seen[blocks]={};
    unsigned unique=0, duplicate=0, corrupt=0;

    Player() { std::memset(audio,128,sizeof audio); }
    void receive(uint32_t seq,const uint8_t* pcm) {
        require(seq<blocks,"sequence outside demo");
        if (seen[seq]) { ++duplicate; return; }
        seen[seq]=true;
        ++unique;
        std::memcpy(audio+seq*samples,pcm,samples);
        for (size_t i=0;i<samples;++i)
            if (pcm[i]!=note(seq*samples+i)) { ++corrupt; break; }
    }
    void wav(const char* path) {
        uint8_t h[44]={};
        std::memcpy(h,"RIFF",4); put32(h+4,36+sizeof audio);
        std::memcpy(h+8,"WAVEfmt ",8); put32(h+16,16);
        h[20]=1; h[22]=1; put32(h+24,sample_rate); put32(h+28,sample_rate);
        h[32]=1; h[34]=8; std::memcpy(h+36,"data",4); put32(h+40,sizeof audio);
        FILE* f=std::fopen(path,"wb"); require(f!=nullptr,"open WAV");
        require(std::fwrite(h,1,sizeof h,f)==sizeof h,"WAV header");
        require(std::fwrite(audio,1,sizeof audio,f)==sizeof audio,"WAV samples");
        require(std::fclose(f)==0,"close WAV");
    }
};
}
bool radio_tx(uint8_t b) { return tx(0,b); }
bool radio_rx(uint8_t& b) { return rx(0,b); }
bool rx_radio_tx(uint8_t b) { return tx(1,b); }
bool rx_radio_rx(uint8_t& b) { return rx(1,b); }

namespace {
void run(bool raw,const char* output) {
    require(::socketpair(AF_UNIX,SOCK_STREAM,0,fd)==0,"local socketpair");
    wire[0]=wire[1]=0;
    Player player;
    unsigned accepted=0;
    if (!raw) {
        require(neith_init(source),"legacy sender init");
        require(rx_neith_init(1),"legacy receiver init");
    }

    for (uint32_t seq=0;seq<blocks;++seq) {
        // Virtual playout clock. Not a wall-clock audio benchmark.
        const uint32_t now=seq*10;
        if (!raw) { neith_update(now); rx_neith_update(now); }
        if (seq==30) continue; // deterministic application-level loss
        unsigned repeats=seq==60?2:1;
        for (unsigned repeat=0;repeat<repeats;++repeat) {
            uint8_t app[4+samples];
            put32(app,seq);
            for (size_t i=0;i<samples;++i) app[4+i]=note(seq*samples+i);
            if (raw) {
                uint8_t frame[8+sizeof app];
                put32(frame,source); put32(frame+4,destination);
                std::memcpy(frame+8,app,sizeof app);
                if (seq==75) frame[12]^=1; // local injected sample corruption
                for (uint8_t b:frame) require(radio_tx(b),"raw byte send");
                for (uint8_t& b:frame) require(rx_radio_rx(b),"raw byte receive");
                require(get32(frame)==source && get32(frame+4)==destination,"raw IDs");
                player.receive(get32(frame+8),frame+12);
            } else {
                require(neith_broadcast(app,sizeof app),"legacy broadcast");
                rx_neith_update(now);
                NeithPacket p;
                require(rx_neith_receive(p),"legacy delivery");
                require(p.source==source && p.destination==UINT64_MAX &&
                        p.length==sizeof app,"legacy packet");
                player.receive(get32(p.payload),p.payload+4);
            }
            ++accepted;
        }
    }

    player.wav(output);
    std::printf("%s accepted=%u unique=%u duplicate=%u missing=%u corrupt=%u "
                "tx_bytes=%u reverse_bytes=%u\n",raw?"RAW":"NEITH_LEGACY",
                accepted,player.unique,player.duplicate,unsigned(blocks)-player.unique,
                player.corrupt,wire[0],wire[1]);
    require(accepted==100 && player.unique==99 && player.duplicate==1 &&
            player.corrupt==(raw?1u:0u),"expected deterministic fault results");
    ::close(fd[0]); ::close(fd[1]);
}
}
int main(int argc,char** argv) {
    if (argc!=3) { std::fprintf(stderr,"usage: stream raw.wav neith.wav\n"); return 2; }
    run(true,argv[1]);
    run(false,argv[2]);
    return 0;
}
