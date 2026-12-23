#pragma once

// One listener, one normalized C4 handler table. Only the network edge uses wire IDs.
namespace MultiProtocol
{
    void Configure();
    void Init();
    bool Enabled();
    double ExperienceFraction(int level,__int64 amount);
    bool Classic(const CUserSocket* s);
    bool Receive(CUserSocket* s, char* body, int frameBytes, BYTE opcode);
    // Returns the start of the second frame, or 0 for a single message.
    int Serialize(CUserSocket* s, BYTE* frame, int& length, int capacity);
    void EnterClassic(CUserSocket* s,bool changed);
    void SendWeight(CUserSocket* s);
    void SendUserInfo(CUserSocket* s, const char* data, int n);
    int Shared(CUserSocket* s, BYTE* packet, int& length, bool appended);
    void Trace(CUserSocket* s, const char* direction, int wire, int native, int n);
}
