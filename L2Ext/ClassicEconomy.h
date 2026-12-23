#pragma once
#include "ClassicLayouts.h"

// Source-110 -> C4/IL bridge. These serializers write the final 110 opcode.
// Only form the result after every row and both list lengths have been verified.
namespace Wire110
{
    struct Context
    {
        ProgressFn fraction;
        int slots,stored,mask,traderLevel,player,level,world,learnLevel;
        bool (*stackable)(int);
        int (*baseLevel)(int);
        int (*abnormal)(int,int);
        int (*visual)(int,int);
        bool (*companion)(int,Writer&);
        int pos[3],closed,petId;
        unsigned char quests[32];
        Context():fraction(0),slots(0),stored(0),mask(0),traderLevel(1),player(0),level(1),world(1),learnLevel(0),stackable(0),
            baseLevel(0),abnormal(0),visual(0),companion(0),closed(1),petId(0)
        {memset(pos,0,sizeof(pos));memset(quests,0,sizeof(quests));}
    };
    inline bool Done(const Reader& r,const Writer& w)
    {
        return r.valid && !r.left && w.valid && w.size>0;
    }
    inline bool Rows(const Reader& r,int count,int bytes)
    {
        return r.valid && count>=0 && bytes>0 && count<=r.left/bytes;
    }
    inline bool Exact(const Reader& r,int count,int bytes)
    {
        return Rows(r,count,bytes) && r.left==count*bytes;
    }
    struct Stock
    {
        int category,object,item,amount,kind,custom,worn,body,enchant,mark,db,first,second,mana,slot;
        Stock():category(0),object(0),item(0),amount(0),kind(0),custom(0),worn(0),
            body(0),enchant(0),mark(0),db(0),first(0),second(0),mana(0),slot(0){}
        void base(Reader& r)
        {
            category=r.h();object=r.d();item=r.d();amount=r.d();kind=r.h();custom=r.h();
        }
        // Trade/store rows have a trailing H. Inventory rows have H before body.
        void trade(Reader& r)
        {
            base(r);worn=custom;custom=0;body=r.d();enchant=r.h();mark=r.h();r.h();
        }
        void inventory(Reader& r,bool il)
        {
            base(r);worn=r.h();body=r.d();enchant=r.h();mark=r.h();
            if(il){unsigned int aug=r.d();first=aug&0xffff;second=aug>>16;mana=r.d();}
        }
        void put(Writer& w,bool aug=false) const
        {
            w.c(aug?1:0);w.d(object);w.d(item);w.c(slot);w.q(amount);
            w.c(kind);w.c(custom);w.h(worn);w.q((unsigned int)body);w.c(enchant);
            w.c(mark);w.d(mana);w.d(-9999);w.c(1);
            if(aug){w.d(first);w.d(second);}
        }
    };

    inline bool MultiRows(Reader& r,Writer& w,int count,bool il)
    {
        if(!Rows(r,count,il?17:9))return false;
        for(int i=0;i<count;++i)
        {
            int row=r.d();
            if(il){int x=r.d(),y=r.d();if(x || y)return false;}
            int flag=r.c(),products=r.h(),ingredients=r.h();
            if(!products || !Rows(r,products,il?22:14))return false;
            w.d(row);w.c(flag);w.zeros(28);w.h(products);w.h(ingredients);
            for(int pass=0;pass<2;pass++)
            {
                if(pass && !Rows(r,ingredients,il?18:10))return false;
                for(int j=0;j<(pass?ingredients:products);++j)
                {
                    int item=r.h();if(!pass)r.d();
                    int type=r.h(),quantity=r.d(),enchant=r.h();
                    if(il)r.take(8);
                    w.d(item);if(!pass)w.q(0);
                    w.h(type);w.q(quantity);w.h(enchant);
                    if(!pass)w.d(100);
                    w.zeros(26);
                    if(!r.valid || !w.valid)return false;
                }
            }
        }
        return Done(r,w);
    }
    inline bool MultiList(Reader& r,Writer& w)
    {
        int list=r.d(),page=r.d(),last=r.d(),limit=r.d(),rows=r.d();
        w.c(0xd0);w.c(0);w.d(list);w.c(0);w.d(page);w.d(last);
        w.d(limit);w.d(rows);w.h(0);w.d(0x20);
        Reader src=r;Writer dst=w;
        if(MultiRows(src,dst,rows,true)){r=src;w=dst;return true;}
        return MultiRows(r,w,rows,false);
    }
    inline bool Shop(int id,Reader& r,Writer& w,const Context& ctx)
    {
        int cash=r.d(),list=r.d(),count=r.h();
        if(!Exact(r,count,32))return false;
        w.c(0xfe);w.h(184);w.d(id==0x10?1:0);
        if(id==0x11){w.q(cash);w.d(list);}
        w.d(ctx.slots);w.h(count);
        for(int i=0;i<count;++i)
        {
            Stock a;a.trade(r);a.custom=a.category;a.worn=0;a.mark=0;
            a.put(w);w.q(r.d());
        }
        if(id==0x10){w.h(0);w.c(0);}
        return Done(r,w);
    }
    inline bool Manor(int id,Reader& r,Writer& w)
    {
        int first=r.d(),count;
        if(id==0xef)
        {
            bool wide=(r.left>=12 && (r.left-12)%22==0);
            __int64 cash=wide?r.q():r.d();
            int grade=r.h();count=r.h();
            w.c(0xf5);w.d(first);w.q(cash);w.h(count);w.h(grade);
        }
        else
        {
            int lease=r.d();count=r.h();
            w.c(id==0xe8?0xe9:0xef);w.q(first);if(id==0xe8)w.d(0);
            w.d(lease);w.h(count);
        }
        if(!Exact(r,count,22))return false;
        for(int i=0;i<count;++i)
        {
            Stock a;a.base(r);a.kind=5;a.slot=-1;a.mana=-1;a.custom=0;
            a.put(w);w.q(r.d());
        }
        return Done(r,w);
    }
    inline bool TradeList(int id,Reader& r,Writer& w,const Context& ctx)
    {
        if(id==0x1e)
        {
            w.c(0x14);w.d(r.d());w.c(ctx.mask);if(!(ctx.mask&16))w.c(ctx.traderLevel);
        }
        else w.c(id==0x20?0x1a:0x1b);
        int count=r.h();w.h(count);
        if(!Exact(r,count,28))return false;
        for(int i=0;i<count;++i){Stock a;a.trade(r);a.put(w,id==0x1e);}
        return Done(r,w);
    }
    inline bool Inventories(int id,Reader& r,Writer& w)
    {
        bool update=(id==0x74 || id==0xb3);
        w.c(id==0x74?0x81:id==0x94?0x9a:id==0xb2?0xb3:0xb4);
        if(id==0x94){w.str(r.str());w.copy(r.take(6));}
        int count=r.h();w.h(count);
        int width=update?30:28;
        bool il=Exact(r,count,width+8);
        if(!il && !Exact(r,count,width))return false;
        for(int i=0;i<count;++i)
        {
            if(update)w.h(r.h());
            Stock a;a.inventory(r,il);
            if(id==0x94)a.worn=a.custom;
            if(!update)a.custom=0;
            if(update && a.worn)a.slot=-1;
            a.put(w,id==0xb2 || a.first!=0 || a.second!=0);
        }
        return Done(r,w);
    }
    inline bool Warehouse(int id,Reader& r,Writer& w,const Context& ctx)
    {
        bool deposit=(id==0x41),parcel=(id==0xc3);
        int group=parcel?r.d():r.h(),cash=r.d(),count=parcel?r.d():r.h();
        bool il=Exact(r,count,40);
        if(!il && !Exact(r,count,32))return false;
        w.c(parcel?0xd2:id);
        if(parcel){w.d(group);w.q(cash);w.d(count);}
        else
        {
            w.h(!deposit && group>2?2:group);w.q(cash);
            if(deposit)w.d(ctx.stored);else w.h(count);
            int stack[512],n=0;
            if(ctx.stackable && count<=512)
            {
                Reader probe=r;
                for(int k=0;k<count;++k)
                {
                    probe.take(6);int item=probe.d();probe.take(il?30:22);
                    if(ctx.stackable(item))stack[n++]=item;
                }
            }
            w.h(n);w.ints(stack,n);
            if(deposit)w.h(count);else w.d(ctx.slots);
        }
        for(int i=0;i<count;++i)
        {
            Stock a;a.trade(r);a.db=r.d();
            if(il){a.first=r.d();a.second=r.d();}
            if(!parcel && !deposit)
            {
                a.slot=a.category;
                if(group>=2)a.first=a.second=0;
            }
            a.put(w,!parcel);w.d(a.db);
            if(!parcel && !deposit)w.zeros(8);
        }
        return Done(r,w);
    }
    inline bool GMStorage(Reader& r,Writer& w)
    {
        w.c(0x9b);w.str(r.str());w.q(r.d());int n=r.h();w.h(n);
        if(!Rows(r,n,22))return false;
        for(int i=0;i<n;++i)
        {
            Stock a;a.base(r);a.custom=0;a.mark=1;
            if(a.kind<=2){a.body=r.d();a.enchant=r.h();r.take(4);}
            a.put(w);w.d(r.d());
        }
        return Done(r,w);
    }

    inline bool PrivateList(int id,Reader& r,Writer& w)
    {
        bool selling=(id==0x9a || id==0x9b),manage=(id==0x9a || id==0xb7);
        w.c(selling?(manage?0xa0:0xa1):(manage?0xbd:0xbe));
        w.d(r.d());if(selling)w.d(r.d());w.q(r.d());
        if(!manage)w.d(0);
        for(int k=0;k<(manage?2:1);++k)
        {
            int n=r.d();w.d(n);
            bool prices=!manage || k!=0;
            int width=selling?(prices?34:30):(manage?(prices?30:22):34);
            if(!Rows(r,n,width))return false;
            for(int i=0;i<n;++i)
            {
                Stock a;
                if(selling)
                {
                    a.kind=r.d();a.object=r.d();a.item=r.d();a.amount=r.d();
                    a.worn=r.h();a.enchant=r.h();a.mark=r.h();a.body=r.d();
                    a.put(w,manage);w.q(r.d());if(prices)w.q(r.d());
                }
                else
                {
                    if(!manage)a.object=r.d();
                    a.item=r.d();a.enchant=r.h();a.amount=r.d();int ref=r.d();
                    if(manage)a.worn=r.h();else a.mark=r.h();
                    a.body=r.d();a.kind=r.h();
                    a.put(w);
                    if(!manage){w.d(i+1);w.q(r.d());w.q(ref);w.q(r.d());}
                    else if(prices){w.q(r.d());w.q(r.d());w.q(a.amount);}
                    else w.q(ref);
                }
            }
        }
        return Done(r,w);
    }

    inline bool Economy(int id,Reader& r,Writer& w,const Context& ctx)
    {
        switch(id)
        {
        case 0xd0:return MultiList(r,w);
        case 0x10:case 0x11:return Shop(id,r,w,ctx);
        case 0xe8:case 0xe9:case 0xef:return Manor(id,r,w);
        case 0x1e:case 0x20:case 0x21:return TradeList(id,r,w,ctx);
        case 0x41:case 0x42:case 0xc3:return Warehouse(id,r,w,ctx);
        case 0x74:case 0x94:case 0xb2:case 0xb3:return Inventories(id,r,w);
        case 0x95:return GMStorage(r,w);
        case 0x9a:case 0x9b:case 0xb7:case 0xb8:return PrivateList(id,r,w);
        }
        return false;
    }
}
