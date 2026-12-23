#ifndef GX_SUPPORT_CHAT_H
#define GX_SUPPORT_CHAT_H
#include <windows.h>
#include <sstream>
#include <string>

// Both cores use the SQLite library shipped with Windows. The web panel owns schema creation.
namespace GXSupport {
struct sqlite3;
struct sqlite3_stmt;
class Database {
    HMODULE library;
    Database(const Database&);
    Database& operator=(const Database&);
public:
    sqlite3 *db;
    int (__cdecl *open_v2)(const char*,sqlite3**,int,const char*);
    int (__cdecl *close)(sqlite3*);
    int (__cdecl *prepare)(sqlite3*,const char*,int,sqlite3_stmt**,const char**);
    int (__cdecl *step)(sqlite3_stmt*);
    int (__cdecl *finish)(sqlite3_stmt*);
    int (__cdecl *bindInt)(sqlite3_stmt*,int,int);
    int (__cdecl *bindText)(sqlite3_stmt*,int,const void*,int,void (__cdecl *)(void*));
    int (__cdecl *integer)(sqlite3_stmt*,int);
    const void* (__cdecl *text16)(sqlite3_stmt*,int);
    int (__cdecl *changes)(sqlite3*);
    int (__cdecl *timeout)(sqlite3*,int);
    template<typename T> bool load(T &fn,const char *name) {
        fn=reinterpret_cast<T>(GetProcAddress(library,name)); return fn!=0;
    }
    Database(const char *path):library(0),db(0) {
        WCHAR folder[MAX_PATH];
        UINT n=GetSystemDirectoryW(folder,MAX_PATH);
        if (!n || n>=MAX_PATH) return;
        library=LoadLibraryW((std::wstring(folder)+L"\\winsqlite3.dll").c_str());
        if (!library || !load(open_v2,"sqlite3_open_v2") || !load(close,"sqlite3_close") ||
            !load(prepare,"sqlite3_prepare_v2") || !load(step,"sqlite3_step") ||
            !load(finish,"sqlite3_finalize") || !load(bindInt,"sqlite3_bind_int") ||
            !load(bindText,"sqlite3_bind_text16") || !load(integer,"sqlite3_column_int") ||
            !load(text16,"sqlite3_column_text16") || !load(changes,"sqlite3_changes") ||
            !load(timeout,"sqlite3_busy_timeout")) return;
        if (open_v2(path,&db,2,0)!=0) { if(db) close(db); db=0; return; }
        timeout(db,100);
    }
    ~Database() {if(db) close(db); if(library) FreeLibrary(library);}
};
struct Query {
    Database &d;
    sqlite3_stmt *s;
    Query(Database &db,const char *sql):d(db),s(0) {if(d.db) d.prepare(d.db,sql,-1,&s,0);}
    ~Query(){if(s) d.finish(s);}
    bool number(int pos,int value){return s && d.bindInt(s,pos,value)==0;}
    int next(){return s?d.step(s):-1;}
    int num(int col){return d.integer(s,col);}
    std::wstring text(int col){const wchar_t *p=(const wchar_t*)d.text16(s,col);return p?p:L"";}
private:
    Query(const Query&); Query& operator=(const Query&);
};
inline std::wstring escape(const std::wstring &s) {
    std::wstring out;
    for(size_t i=0;i<s.size();++i) {
        switch(s[i]) {
            case L'&': out+=L"&amp;"; break;
            case L'<': out+=L"&lt;"; break;
            case L'>': out+=L"&gt;"; break;
            case L'"': out+=L"&quot;"; break;
            default: out+=s[i];
        }
    }
    return out;
}
inline bool active(const char *path,int player) {
    Database db(path);
    Query q(db,"SELECT 1 FROM tickets WHERE player=? AND closed IS NULL");
    return q.number(1,player) && q.next()==100;
}
inline std::wstring page(const char *path,int player,const std::wstring &command) {
    const std::wstring unavailable=L"<html><body>Soporte no disponible en este momento.</body></html>";
    Database db(path);
    if(!db.db || player<=0) return unavailable;
    std::wstring notice;
    int before=0;
    if(command.find(L"gx_support_reply?t=")==0) {
        int ticket=0,previous=0;
        const std::wstring prefix=L"gx_support_reply?t=";
        size_t prev=command.find(L"&prev=",prefix.size()), text=command.find(L"&text="), end=command.rfind(L"&end=1");
        if(prev==std::wstring::npos || text==std::wstring::npos || end==std::wstring::npos ||
            text<prev+6 || end<text+6 || end+6!=command.size()) return unavailable;
        std::wistringstream ticketArg(command.substr(prefix.size(),prev-prefix.size())), prevArg(command.substr(prev+6,text-prev-6));
        if(!(ticketArg>>ticket) || !(prevArg>>previous) || ticket<=0 || previous<0) return unavailable;
        std::wstring body=command.substr(text+6,end-text-6);
        size_t first=body.find_first_not_of(L" \t"),last=body.find_last_not_of(L" \t");
        if(first!=std::wstring::npos) body=body.substr(first,last-first+1);
        if(first==std::wstring::npos || body.size()>160 || body.find_first_of(L"\r\n")!=std::wstring::npos) {
            notice=L"Escribi entre 1 y 160 caracteres.";
        } else {
            Query send(db,"INSERT INTO messages(ticket,side,body,created) "
                "SELECT id,'player',?,CAST(strftime('%s','now') AS INTEGER) FROM tickets "
                "WHERE id=? AND player=? AND closed IS NULL AND "
                "COALESCE((SELECT MAX(id) FROM messages WHERE ticket=tickets.id AND side='player'),0)=?");
            if(!send.s || db.bindText(send.s,1,body.c_str(),(int)(body.size()*sizeof(wchar_t)),0)!=0 ||
                !send.number(2,ticket) || !send.number(3,player) || !send.number(4,previous) || send.next()!=101)
                return unavailable;
            if(!db.changes(db.db)) notice=L"La conversacion cambio. Revisa el historial.";
        }
    } else if(command.find(L"gx_support_page?before=")==0) {
        std::wistringstream args(command.substr(std::wstring(L"gx_support_page?before=").size()));
        if(!(args>>before) || before<0) before=0;
    }
    Query open(db,"SELECT id,COALESCE((SELECT MAX(id) FROM messages WHERE ticket=tickets.id AND side='player'),0) "
        "FROM tickets WHERE player=? AND closed IS NULL");
    if(!open.number(1,player)) return unavailable;
    int status=open.next(),ticket=0,previous=0;
    if(status==100) {ticket=open.num(0);previous=open.num(1);} else if(status!=101) return unavailable;
    Query rows(db,"SELECT m.id,m.side,m.body,strftime('%d/%m %H:%M',m.created,'unixepoch','localtime'),m.ticket "
        "FROM messages m JOIN tickets t ON t.id=m.ticket WHERE t.player=? AND (?=0 OR m.id<?) ORDER BY m.id DESC LIMIT 4");
    if(!rows.number(1,player)||!rows.number(2,before)||!rows.number(3,before)) return unavailable;
    std::wstring history; int oldest=0,count=0;
    while((status=rows.next())==100 && count<3) {
        std::wostringstream line;
        line<<L"<font color=\"LEVEL\">#"<<rows.num(4)<<L" - "<<rows.text(3)<<L" - "
            <<(rows.text(1)==L"staff"?L"Soporte":L"Vos")<<L"</font><br1>"<<escape(rows.text(2))<<L"<br><br>";
        history=line.str()+history; oldest=rows.num(0);++count;
    }
    if(status!=100 && status!=101) return unavailable;
    std::wostringstream html;
    html<<L"<html><body><center>Chat con soporte</center><br>"<<notice<<L"<br>"
        <<(history.empty()?L"No hay mensajes.":history)<<L"<br>";
    if(count==3 && status==100) html<<L"<a action=\"bypass -h gx_support_page?before="<<oldest<<L"\">Ver anteriores</a><br>";
    html<<L"<a action=\"bypass -h gx_support_page?before=0\">Ver ultimos mensajes</a><br>";
    if(ticket && !before) html<<L"Tu respuesta:<br><edit var=\"respuesta\" width=230 length=160><br>"
        <<L"<a action=\"bypass -h gx_support_reply?t="<<ticket<<L"&prev="<<previous<<L"&text= $respuesta &end=1\">Enviar respuesta</a>"
        <<L"<br>Tambien podes escribir .responder seguido del mensaje en el chat general.";
    else if(!ticket) html<<L"Solo lectura. Un administrador puede iniciar una conversacion.";
    html<<L"</body></html>";
    return html.str();
}
inline std::wstring reply(const char *path,int player,const std::wstring &body) {
    std::wstring cmd=L"gx_support_page?before=0";
    {
        Database db(path);
        Query q(db,"SELECT id,COALESCE((SELECT MAX(id) FROM messages WHERE ticket=tickets.id AND side='player'),0) FROM tickets WHERE player=? AND closed IS NULL");
        if(q.number(1,player) && q.next()==100) {
            std::wostringstream out;
            out<<L"gx_support_reply?t="<<q.num(0)<<L"&prev="<<q.num(1)<<L"&text="<<body<<L"&end=1";
            cmd=out.str();
        }
    }
    return page(path,player,cmd);
}
}
#endif
