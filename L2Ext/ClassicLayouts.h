#pragma once
// Binary layouts for the C4 packets produced by this project, not the extended
// C4 structures that the reference server keeps in its own CacheD.
// vs2005 x64 and little endian. Never read unaligned 64-bit values via casts.
namespace Wire110
{
    struct View
    {
        const unsigned char* data; int n;
        View(const unsigned char* p=0,int len=0):data(p),n(len){}
    };
    class Reader
    {
        const unsigned char* p;
    public:
        int left;
        bool valid;
        Reader(const unsigned char* b,int n):p(b),left(n),valid(b && n>=0){}
        View take(int n)
        {
            if(!valid || n<0 || n>left){valid=false;return View();}
            View v(p,n);p+=n;left-=n;return v;
        }
        template<class T>T get()
        {
            T result=0;
            View v=take(sizeof(T));
            if(valid) memcpy(&result,v.data,sizeof(T));
            return result;
        }
        int d(){return get<int>();}
        int c(){return get<unsigned char>();}
        int h(){return get<unsigned short>();}
        double f(){return get<double>();}
        __int64 q(){return get<__int64>();}
        View str()
        {
            for(int i=0;valid && i+1<left;i+=2)
                if(!p[i] && !p[i+1]){View v=take(i);take(2);return v;}
            valid=false;return View();
        }
        void ints(int* v,int count){for(int i=0;i<count;++i)v[i]=d();}
    };
    class Writer
    {
        unsigned char* p;
        int capacity;
    public:
        int size;
        bool valid;
        Writer(unsigned char* b,int n):p(b),capacity(n),size(0),valid(b!=0 && n>0){}
        void bytes(const void* b,int n)
        {
            if(!valid || n<0 || n>capacity-size || (n && !b)){valid=false;return;}
            if(n) memcpy(p+size,b,n);
            size+=n;
        }
        void copy(View v){bytes(v.data,v.n);}
        void str(View v){copy(v);h(0);}
        void c(int n){unsigned char v=(unsigned char)n;bytes(&v,1);}
        void h(int n){unsigned short v=(unsigned short)n;bytes(&v,2);}
        void d(int v){bytes(&v,4);}
        void f(double v){bytes(&v,8);}
        void e(float v){bytes(&v,4);}
        void q(__int64 v){bytes(&v,8);}
        void zeros(int n)
        {
            if(!valid || n<0 || n>capacity-size){valid=false;return;}
            memset(p+size,0,n);size+=n;
        }
        void ints(const int* v,int count){bytes(v,count*4);}
    };

    // First identifier stays in C4 space until the per-socket dispatch.
    typedef double (*ProgressFn)(int,__int64);
    // Source-110 TeleportToLocation.cpp: 22 plus FE 14A, same payload.
    // Called only on a complete 110 frame, never on the shared source.
    inline int TeleportPair(unsigned char* frame,int& size,int capacity)
    {
        if(!frame || size!=31 || capacity<64 || frame[0]!=31 || frame[1] || frame[2]!=0x22)
            return 0;
        Writer second(frame+size,capacity-size);
        second.h(33);second.c(0xfe);second.h(0x14a);second.bytes(frame+3,28);
        if(!second.valid || second.size!=33)return 0;
        const int split=size;
        size+=second.size;
        return split;
    }

    inline double Fraction(__int64 amount,__int64 low,__int64 high)
    {
        if(high<=low || amount<=low)return 0;
        if(amount>=high)return 1;
        return double(amount-low)/double(high-low);
    }
    struct SideInfo
    {
        int id,cubicCount,fishing;
        View cubeIds,point;
        SideInfo():id(0),cubicCount(0),fishing(0){}
    };
    inline bool UserInfo(Reader& r,Writer& w,Writer& slots,SideInfo* side=0,ProgressFn fraction=0)
    {
        int xyz[3];r.ints(xyz,3);r.d();int id=r.d();
        View name=r.str();
        int race=r.d(),sex=r.d(),base=r.d(),level=r.d();
        __int64 xp=r.q();
        int attrs[6];r.ints(attrs,6);
        int hpMax=r.d(),hp=r.d(),mpMax=r.d(),mp=r.d(),sp=r.d();
        r.take(12);
        int db[17],items[17],aug[17];
        r.ints(db,17);r.ints(items,17);r.ints(aug,17);
        int combat[10];r.ints(combat,10);
        int flag=r.d(),karma=r.d(),speeds[8];r.ints(speeds,8);
        View mult=r.take(16),bounds=r.take(16),hair=r.take(12);
        int gm=r.d();
        View title=r.str();
        int clan=r.d(),crest=r.d(),ally=r.d(),allyCrest=r.d(),relation=r.d();
        int mount=r.c(),store=r.c(),craft=r.c(),pk=r.d(),pvp=r.d();
        int cubics=r.h();View cubeIds=r.take(cubics*2);
        int party=r.c();r.take(5);
        int rights=r.d(),recLeft=r.h(),recHave=r.h();r.d();
        int limit=r.h(),cls=r.d();r.d();
        int cpMax=r.d(),cp=r.d(),enchant=r.c(),team=r.c(),crestLarge=r.d();
        int noble=r.c(),hero=r.c(),fishing=r.c();View point=r.take(12);
        int nameColor=r.d(),move=r.c(),rank=r.d(),pledgeType=r.d(),titleColor=r.d(),cursed=r.d();
        r.d();
        if(!r.valid || r.left || name.n>128 || title.n>1024) return false;
        if(side)
        {
            side->id=id;side->cubicCount=cubics;side->cubeIds=cubeIds;
            side->fishing=fishing;side->point=point;
        }
        w.c(4);w.d(id);w.d(372+name.n+title.n);
        w.h(24);w.c(255);w.c(255);w.c(255);w.d(relation);
        w.h(16+name.n);w.h(name.n/2);w.copy(name);w.c(gm);w.c(race);w.c(sex);w.d(base);w.d(cls);w.c(level);
        w.h(18);for(int i=0;i<6;++i) w.h(attrs[i]);w.d(0);
        w.h(14);w.d(hpMax);w.d(mpMax);w.d(cpMax);
        w.h(38);w.d(hp);w.d(mp);w.d(cp);w.q((unsigned int)sp);w.q(xp);w.f(fraction?fraction(level,xp):0);
        w.h(4);w.c(enchant);w.c(0);
        w.h(15);w.copy(hair);w.c(1);
        w.h(6);w.c(mount);w.c(store);w.c(craft);w.c(0);
        w.h(56);w.h(0);w.ints(combat,9);w.d(combat[3]);w.d(combat[9]);w.d(combat[4]);w.d(0);
        w.h(14);w.zeros(12);
        w.h(18);w.ints(xyz,3);w.d(0);
        w.h(18);for(int i=0;i<8;++i)w.h(speeds[i]);
        w.h(18);w.copy(mult);w.h(18);w.copy(bounds);
        w.h(5);w.zeros(3);
        w.h(32+title.n);w.h(title.n/2);w.copy(title);w.h(pledgeType);
        w.d(clan);w.d(crestLarge);w.d(crest);w.d(rights);w.c(0);w.d(ally);w.d(allyCrest);w.c(party);
        w.h(22);w.c(flag);w.d(0u-(unsigned)karma);w.c(noble);w.c(hero);w.c(rank);w.d(pk);w.d(pvp);w.h(0);w.h(recLeft);
        w.h(15);w.d(0);w.c(0);w.d(0);w.d(recHave);
        w.h(9);w.h(0);w.c(team);w.d(0);
        w.h(4);w.c(0);w.c(move);
        w.h(10);w.d(nameColor);w.d(titleColor);
        w.h(9);w.d(0);w.h(limit);w.c(cursed!=0);
        w.h(9);w.zeros(7);
        slots.c(0xfe);slots.h(0x156);slots.d(id);slots.h(33);slots.d(-1);slots.c(255);
        for(int i=0;i<33;++i)
        {
            slots.h(22);
            if(i>=17){slots.zeros(20);continue;}
            slots.d(db[i]);slots.d(items[i]);slots.d(aug[i]&65535);
            slots.d((unsigned)aug[i]>>16);slots.d(0);
        }
        return w.valid && slots.valid;
    }

    inline bool Npc(Reader& r,Writer& w,int hp,int mp,int maxHp,int maxMp,bool summon=false)
    {
        int id=r.d(),templ=r.d(),attackable=r.d();
        View xyzh=r.take(16);r.d();int matk=r.d(),patk=r.d();
        r.take(32);
        double movement=r.f(),atk=r.f();r.take(16);
        View equip=r.take(12);
        int show=r.c(),running=r.c(),combat=r.c(),dead=r.c(),spawn=r.c();
        View name=r.str(),title=r.str();
        r.d();int flag=r.d(),karma=r.d();r.d();
        int clan=r.d(),crest=r.d(),ally=r.d(),allyCrest=r.d();
        int env=r.c(),team=r.c();r.take(16);int enchant=r.d(),flying=r.d();
        if(!r.valid || r.left || title.n>248 || name.n>1024)return false;
        if(summon){w.c(0xfe);w.h(0x15e);}else w.c(0x16);
        w.d(id);w.c(spawn);w.h(37);
        w.c(0xfd);w.c(255);w.c(255);w.c(0xfb);w.c(0xfc);
        w.c(7+title.n);w.c(attackable);w.d(0);w.str(title);
        w.h(129+name.n);w.d(templ);w.copy(xyzh);w.d(patk);w.d(matk);
        w.e((float)movement);w.e((float)atk);w.copy(equip);
        w.c(1);w.c(running);w.c(env);w.c(team);w.d(enchant);w.d(flying);w.zeros(16);
        w.d(hp);w.d(mp);w.d(maxHp);w.d(maxMp);w.c(0);w.str(name);
        w.d(-1);w.d(-1);w.c(flag);w.d(0u-(unsigned)karma);
        w.d(clan);w.d(crest);w.d(0);w.d(ally);w.d(allyCrest);
        w.c((combat?1:0)|(dead?2:0)|4|(show?8:0));w.h(0);
        return w.valid;
    }


    // The C4 broadcast API allocates one common frame. Three trailing reserved
    // bytes allow the longest Classic Character record to fit also in an append.
    inline bool EndCharacter(Reader& r)
    {
        if(!r.valid)return false;
        if(r.left==0)return true;
        if(r.left!=3)return false;
        return r.c()==0 && r.c()==0 && r.c()==0 && r.valid;
    }
    inline int HitFlags(int b)
    {
        if(b&128)return 1;
        return ((b&16)?8:0)|((b&32)?4:0)|((b&64)?2:0);
    }
    typedef int (*SkillBaseFn)(int);
    inline int SkillCode(Writer& w,int skill,int level,SkillBaseFn baseLevel)
    {
        int base=baseLevel && level>100?baseLevel(skill):0;
        if(base>0 && level>base){w.h(base);w.h(level);return base;}
        w.h(level);w.h(0);return level;
    }
    inline bool Combat(unsigned char id,Reader& r,Writer& w,int tx,int ty,int tz,int grade,SkillBaseFn baseLevel=0)
    {
        w.c(id);
        if(id==5)
        {
            View ids=r.take(8);int damage=r.d(),flags=r.c();
            View loc=r.take(12);int count=r.h();
            if(!r.valid || count>990 || r.left!=count*9)return false;
            w.copy(ids);w.d(0);w.d(damage);w.d(HitFlags(flags));w.d(grade);
            w.copy(loc);w.h(count);
            for(int j=0;j<count;j++)
            {
                w.copy(r.take(8));w.d(HitFlags(r.c()));w.d(grade);
            }
            w.d(tx);w.d(ty);w.d(tz);
        }
        else if(id==0x48)
        {
            w.d(0);w.copy(r.take(8));int skill=r.d();w.d(skill);
            SkillCode(w,skill,r.d(),baseLevel);w.d(r.d());w.d(-1);
            w.copy(r.take(16));
            int fatal=r.h();if(!r.valid || fatal>512)return false;
            w.h(fatal);w.copy(r.take(2*fatal));
            int count=r.h();if(!r.valid || count>512 || r.left!=count*12)return false;
            w.h(count);w.copy(r.take(count*12));w.d(tx);w.d(ty);w.d(tz);w.zeros(8);
        }
        else if(id==0x60)
        {
            w.copy(r.take(24));w.d(tx);w.d(ty);w.d(tz);w.zeros(12);
        }
        else return false;
        return r.valid && w.valid && r.left==0;
    }

    inline bool Character(Reader& r,Writer& w,int cp,int maxHp,int hp,int maxMp,int mp)
    {
        View xyz=r.take(12);r.d();int id=r.d();View name=r.str();
        int race=r.d(),sex=r.d(),base=r.d();
        int items[12],aug[12];r.ints(items,12);r.ints(aug,12);
        int flag=r.d(),karma=r.d(),matk=r.d(),patk=r.d();r.d();r.d();
        int speeds[8];r.ints(speeds,8);
        View multBoundsHair=r.take(44),title=r.str(),clan=r.take(16);r.d();
        View states=r.take(7);int count=r.h();View cubics=r.take(2*count);
        int party=r.c();r.d();r.c();
        int rec=r.h(),mount=r.d(),cls=r.d();r.d();
        View extra=r.take(25);
        int heading=r.d(),rank=r.d(),pledgeType=r.d(),titleColor=r.d(),cursed=r.d(),rep=r.d();
        if(!EndCharacter(r) || name.n>128 || title.n>1024)return false;
        w.c(3);w.c(0);w.copy(xyz);w.d(0);w.d(id);w.str(name);
        w.h(race);w.c(sex);w.d(base);w.ints(items,12);
        for(int i=0;i<3;++i){w.d(aug[2]&65535);w.d((unsigned)aug[2]>>16);}
        w.c(0);const int visual[]={2,3,9,4,5,6,7,10,11};
        for(int i=0;i<9;++i)w.d(items[visual[i]]);
        w.c(flag);w.d(0u-(unsigned)karma);w.d(matk);w.d(patk);
        for(int i=0;i<8;++i)w.h(speeds[i]);
        w.copy(multBoundsHair);w.str(title);w.copy(clan);w.copy(states);
        w.h(count);w.copy(cubics);w.c(party);w.c(0);w.h(rec);w.d(mount);w.d(cls);w.d(0);
        w.copy(extra);w.d(heading);w.c(rank);w.h(pledgeType);w.d(titleColor);w.c(cursed);
        w.d(rep);w.d(0);w.d(0);w.c(0);
        w.d(cp);w.d(maxHp);w.d(hp);w.d(maxMp);w.d(mp);w.c(0);w.d(0);
        w.c(0);w.c(1);w.c(0);
        return w.valid;
    }


    // Only convert extended messages whose C4 layout we recognise. Never
    // translate 0x156 (equipment) or 0x10b (name check) a second time.
    inline bool Extended(Reader& r, Writer& w)
    {
        int sub=r.h();if(!r.valid)return false;
        w.c(0xfe);
        if(sub==0x12 && r.left==8)
        {
            int item=r.d(),state=r.d(),group=0;
            if(item==5789 || item==1835 || (item>=1463 && item<=1467) ||
                (item>=2509 && item<=2514) || item==6645)group=1;
            else if(item==5790 || (item>=3947 && item<=3952) || item==6647 || item==6646)group=2;
            w.h(0x0c);w.d(item);w.d(state);w.d(group);
        }
        else if(sub==0x2e && r.left==28)
        {
            w.h(0x2f);w.copy(r.take(28));w.d(0);w.d(0);w.d(40);w.d(40);
        }
        else
        {
            if(sub==0x19 && !r.left)sub=0x20;
            else if(sub==0x1a && r.left==4)sub=0x21;
            else if(sub==0x2b && r.left==1)sub=0x7d;
            else if(sub==0x2d && !r.left)sub=0x2e;
            w.h(sub);w.copy(r.take(r.left));
        }
        return r.valid && w.valid && r.left==0;
    }

    // Expand literal newlines only in notices authored by the server.
    // Use wire bytes to keep unaligned UTF-16 strings safe.
    inline void NoticeText(Writer& w,View v)
    {
        int p=0;
        for(int i=0;i+3<v.n;i+=2)
        {
            if(v.data[i]==92 && !v.data[i+1] && v.data[i+2]==110 && !v.data[i+3])
            {
                w.bytes(v.data+p,i-p);
                w.h(10);
                p=i+4;
                i+=2;
            }
        }
        if(p<v.n)w.bytes(v.data+p,v.n-p);
        w.h(0);
    }

    inline bool Lists(unsigned char id,Reader& r,Writer& w,SkillBaseFn baseLevel=0,bool splitQuest=false)
    {
        w.c(id);
        if(id==0x1b || id==0x27)
        {
            bool full=(id==0x1b);
            if(full)w.h(r.h());
            int count=r.h();
            if(count>430 || r.left!=count*(full?36:38))return false;
            int sent=count;
            if(full && splitQuest)
            {
                Reader scan=r;
                for(int j=0;j<count;++j)
                {
                    scan.take(14);if(scan.h()==3)--sent;
                    scan.take(20);
                }
            }
            w.h(sent);
            for(int i=0;i<count;++i)
            {
                if(!full) w.h(r.h());
                r.h();
                int obj=r.d(),templateId=r.d();unsigned int number=(unsigned int)r.d();
                int type=r.h(),custom=r.h(),worn=r.h();
                unsigned int body=(unsigned int)r.d();
                int enchant=r.h(),custom2=r.h();
                unsigned int aug=r.d();int mana=r.d();
                if(full && splitQuest && type==3)continue;
                w.c(aug?1:0);w.d(obj);w.d(templateId);w.c(0);w.q(number);
                w.c(type);w.c(custom);w.h(worn);w.q(body);w.c(enchant);w.c(custom2);
                w.d(mana);w.d(-9999);w.c(1);
                if(aug){w.d(aug&65535);w.d(aug>>16);}
            }
            if(full)w.h(0);
        }
        else if(id==0x0e)
        {
            w.d(r.d());int count=r.d();
            if(count<0 || count>255 || r.left!=8*count)return false;
            w.d(0);w.c(0);w.c(count);
            for(int i=0;i<count;++i){w.c(r.d());w.d(r.d());}
        }
        else if(id==0x45 || id==0x44)
        {
            int count=id==0x45?r.d():1;
            if(count<0 || count>288)return false;
            if(id==0x45)w.d(count);
            for(int i=0;i<count;++i)
            {
                int type=r.d();w.d(type);w.d(r.d());int item=r.d();w.d(item);
                if(type==2)
                {
                    SkillCode(w,item,r.d(),baseLevel);w.d(0);w.c(r.c());w.d(r.d());
                }
                else if(type==1)
                {
                    w.d(r.d());
                    if(id==0x45 || r.left>=16)
                    {
                        w.d(r.d());w.d(r.d());w.d(r.d());w.d(r.h());w.d(r.h());w.d(0);
                    }
                    else{w.d(-1);w.zeros(20);}
                }
                else w.d(r.d());
            }
        }

        else if(id==0x06)
        {
            // No feather or item-based resurrection on the C4 backend.
            w.copy(r.take(24));r.d();w.zeros(25);
        }
        else if(id==0x2d)
        {
            w.copy(r.take(8));w.d(0);
        }
        else if(id==0x7f)
        {
            int count=r.h();
            if(!r.valid || count>1300 || r.left!=count*10)return false;
            w.h(count);
            for(int i=0;i<count;++i)
            {
                w.d(r.d());w.h(r.h());w.d(0);
                int seconds=r.d();w.h(seconds>65534?65534:seconds);
            }
        }
        else if(id==0x28)
        {
            w.copy(r.take(16));w.zeros(12);r.take(r.left);
        }
        else if(id==0x61)
        {
            w.copy(r.take(20));w.c(0);
        }
        else if(id==0x4a)
        {
            const int sender=r.d(),channel=r.d();
            View name=r.str(),message=r.str();
            w.d(sender);w.d(channel);w.str(name);w.d(-1);
            if(!sender && !name.n && (channel==10 || channel==18))
                NoticeText(w,message);
            else w.str(message);
            w.h(0);
        }
        else return false;
        return r.valid && r.left==0 && w.valid;
    }
}
