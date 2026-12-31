// Members of the portable server state. Uses the same catalog, treasury,
// capture ownership, setup strip, entrance sites and scoring ledger as local play.
    bool configure(const FCMatch::Config& c,const FCCatalogData::Table& cards,const FCCatalogData::Table& hq){
        if(configured||connected||!FCMatch::Valid(c)||!FCMatch::Playable(c.Map))return false;
        decltype(shelves) temp;
        for(int i=0;i<FCMenu::Groups;++i){
            auto shelf=FCSoloTreasury::FullRosterFromCatalog(cards,hq,i);if(!shelf)return false;
            temp[i]=std::move(*shelf);
        }
        options=c;{const FCAuthoredMap::Scoped MapScope(options.Map);anchors[0]=Base(0);anchors[1]=Base(1);}shelves=std::move(temp);destruction=c.Rule==FCMatch::Mode::Destruction;configured=true;return true;
    }
    bool setDeck(int s,int group,int slot,const FCMenu::Items& items){
        if(!occupied(s)||running||deployment||result||!FCMenu::Index(group,FCMenu::Groups)||
           !FCMenu::Index(slot,FCMenu::Slots)||FCMenu::Validate(items)!=FCMenu::Reject::None)return false;
        selections[s]={group,slot,items};ready&=~(1<<s);return true;
    }
    auto availability(int s,int local)const{return wallets[s].Get(WalletSide,local);}
    bool listed(int s,int local)const{
        if(!occupied(s)||!FCSoloTreasury::RosterCard(local))return false;
        const auto& d=selections[s].Items;
        return local==48||std::find(d.begin(),d.end(),local)!=d.end();
    }
    int presence(int area)const{
        const FCAuthoredMap::Scoped MapScope(options.Map);
        int bits=0;for(auto& u:units)if(u.type==48&&u.active()&&Area::Contains(area,{u.pos.X,u.pos.Y}))bits|=1<<(u.seat&1);
        return bits;
    }
    bool entranceOpen(int s,int area)const{
        const FCAuthoredMap::Scoped MapScope(options.Map);
        if(!Area::ValidIndex(area)||!Area::MapAreas()[area].IsEntrance||!running||result)return false;
        const auto* z=control.point(area);if(!z)return false;
        const int bits=presence(area),side=s&1;
        return FCShilnaReserve::Evaluate({running,true,bits==3,!!(bits&(1<<side)),FCShilnaReserve::Team(int(z->owner)),
            side?FCShilnaReserve::Team::Teal:FCShilnaReserve::Team::Amber})==FCShilnaReserve::State::Open;
    }
    static Order::Bounds deployZone(int s){
        const FCAuthoredMap::Scoped MapScope(FCAuthoredMap::Id::Shilna);
        return FCDeployment::Zone(Board,Base(s&1),Base(1-(s&1)),FCDeployment::Depth::HalfAtRearEdge);
    }
    Order::Bounds setupBounds(int s)const{
        return FCDeployment::Zone(board(),anchors[s&1],anchors[1-(s&1)],FCDeployment::Depth::HalfAtRearEdge);
    }
    FootShape shape(int group,int local)const{
        const FCAuthoredMap::Scoped MapScope(options.Map);const double K=FCAuthoredMap::Scale();
        return readFoot?readFoot(group,local):FootShape{{9.*K,9.*K},5.*K};
    }
    bool terrainAllows(Point p,FootShape f)const{
        const FCAuthoredMap::Scoped MapScope(options.Map);
        return FCDeployment::FitsFootprint(board(),p,f.half)&&FCShilnaSetupSurface::ClearFootprint(p,f.half)&&
               (!worldClear||worldClear(p,f));
    }
    bool validPos(Point p,FootShape f,bool keepEntrances)const{
        const FCAuthoredMap::Scoped MapScope(options.Map);
        if((keepEntrances&&!FCShilnaSetupSurface::KeepsEntrancesFree(p,f.half))||!terrainAllows(p,f))return false;
        for(auto& u:units)if(u.active()&&FCDeployment::Overlap(p,f.half,u.pos,shape(selections[u.seat].Group,u.type).half))return false;
        return true;
    }
    bool site(int s,int chosenArea,Point& p,FootShape f,bool air=false)const{
        const FCAuthoredMap::Scoped MapScope(options.Map);
        if(deployment||air){
            auto z=setupBounds(s); const double span=z.Max.Y-z.Min.Y;
            if(span<=0)return false;
            const auto base=anchors[s&1];
            const double cy=std::clamp(base.Y+((s&1)?1700.:-1700.),z.Min.Y+50,z.Max.Y-50);
            for(int j=0;j<90;++j)for(int k=0;k<8;++k){
                const double x=(s&1)?z.Max.X-f.half.X-16.-k*50:z.Min.X+f.half.X+16.+k*50;
                const double y=cy+(j==0?0:((j&1)?1:-1)*double((j+1)/2)*53.);
                Point q{x,y};
                if(FCDeployment::FitsFootprint(z,q,f.half)&&validPos(q,f,true)){p=q;return true;}
            }
            return false;
        }
        int explicitSlot=-1;
        if(chosenArea!=-1){
            for(int i=0;i<int(FCShilnaReserve::SlotCount());++i)if(FCShilnaReserve::AreaFor(i)==chosenArea)explicitSlot=i;
            if(explicitSlot<0)return false;
        }
        int slot=FCShilnaReserve::Choose(explicitSlot,[&](int i){return entranceOpen(s,FCShilnaReserve::AreaFor(i));});
        if(slot<0)return false;
        const auto Entrances=FCShilnaReserveSpawn::ForMap();
        if(slot>=int(Entrances.size()))return false;
        for(const auto& entry:Entrances[slot].Sites)
            if(std::isfinite(entry.X)&&std::isfinite(entry.Y)&&validPos({entry.X,entry.Y},f,false)){p={entry.X,entry.Y};return true;}
        return false;
    }
    bool makeUnit(int s,int local,int carrier,Point p,bool opening=false){
        const int group=selections[s].Group, stable=FCCombatCatalog::StableCardId(group,local);
        if(stable<0)return false;
        const bool rider=FCInfantryTransportCatalog::IsRiderLocal(local);
        if(rider&&carrier<0)carrier=FCInfantryTransportCatalog::DefaultCarrierLocal(local);
        if((!rider&&carrier!=-1)||(rider&&(!FCInfantryTransportCatalog::IsPairedCarrierLocal(carrier)||
           !FCInfantryTransportCatalog::IsPermittedPair(group,local,carrier))))return false;
        const auto carrierOffer=availability(s,carrier);
        if(rider&&(!carrierOffer.Price||(carrier!=FCInfantryTransportCatalog::DefaultCarrierLocal(local)&&!carrierOffer.Stock)))return false;
        const int n=rider?2:1;
        if(units.size()+n>Score::MaxTokens)return false;
        const int first=int(units.size())+1;
        auto build=[&](int id,int k){
            const int cardId=FCCombatCatalog::StableCardId(group,k);
            Unit u{id,s,k,cardId,p};
            u.yaw=(s&1)?180:0;u.hp.Initialize(int(u.card().MaxHP),int(u.card().ArmorPct));
            return u;
        };
        auto u=build(first,local);
        if(rider)u.riderOf=first+1;
        if(running){
            // Carry both registrations in a temporary transaction before publishing the pieces.
            auto next=ledger;
            if(!next.register_token({unsigned(first),team(s),std::uint16_t(availability(s,local).Price),true})||
               (rider&&!next.register_token({unsigned(first+1),team(s),0,false})))return false;
            ledger=std::move(next);
        }
        units.push_back(u);
        if(rider){auto v=build(first+1,carrier);v.included=true;units.push_back(v);}
        return true;
    }
    bool spawn(int s,int local,int carrier=-1,int area=-1){
        if((!deployment&&!running)||result||!listed(s,local)||!wallets[s].CanBuy(WalletSide,local))return false;
        if(FCFieldOrders::Plane(local)){
            if(carrier!=-1||!hangars[s].Order(wallets[s],local))return false;
            if(deployment)ready&=~(1<<s);
            return true;
        }
        const int tr=FCInfantryTransportCatalog::IsRiderLocal(local)?(carrier<0?FCInfantryTransportCatalog::DefaultCarrierLocal(local):carrier):local;
        if(!FCSoloTreasury::RosterCard(tr))return false;
        Point p;if(!site(s,area,p,shape(selections[s].Group,tr)))return false;
        const bool ok=wallets[s].Purchase(WalletSide,local,[&]{return makeUnit(s,local,carrier,p);});
        if(ok&&deployment)ready&=~(1<<s);return ok;
    }
    bool launch(int s,int local){
        if(!running||result||!listed(s,local))return false;
        return hangars[s].Launch(local,true,[&]{
            Point p;
            return site(s,-1,p,shape(selections[s].Group,local),true)&&makeUnit(s,local,-1,p);
        });
    }
    bool begin(int s){
        const FCAuthoredMap::Scoped MapScope(options.Map);
        if(!configured||s!=host||!occupied(s)||running||result||!CanLaunch(connected,ready))return false;
        if(!deployment){
            // Fail atomically even when the map cannot place a full team's starting formation.
            auto next=*this;next.deployment=true;next.ready=0;
            for(int i=0;i<slots;++i)if(occupied(i)){
                auto& w=next.wallets[i];auto& sel=next.selections[i];
                auto& shelf=next.shelves[sel.Group];
                if(!w.SetUp(options.StartingReserve,shelf,shelf,true))return false;
                if(!w.OpeningPlacedOrders({},{},[&]{
                    for(int loc:{FCFieldOrders::Command,FCFieldOrders::Depot}){
                        Point p;
                        if(!next.site(i,-1,p,next.shape(sel.Group,loc))||!next.makeUnit(i,loc,-1,p,true))return false;
                        next.units.back().depot=loc==FCFieldOrders::Depot;
                    }
                    return true;
                },true))return false;
            }
            *this=std::move(next);return true;
        }
        auto next=*this;
        if(!next.ledger.start({destruction?Score::Mode::Destruction:Score::Mode::Capture,
                unsigned(options.Minutes),unsigned(options.Limit)})||
           !next.control.start({Area::MapCount(),FCMatch::Rules(options).ClaimSeconds,86400,10000000,true}))return false;
        for(auto& u:next.units){
            const int value=u.included?0:next.availability(u.seat,u.type).Price;
            if(!next.ledger.register_token({unsigned(u.id),team(u.seat),std::uint16_t(value),!u.included}))return false;
        }
        for(int i=0;i<slots;++i)if(occupied(i)&&!next.wallets[i].Begin())return false;
        next.deployment=false;next.running=true;*this=std::move(next);return true;
    }
    bool place(int s,const std::vector<int>& ids,Point target){
        const FCAuthoredMap::Scoped MapScope(options.Map);
        if(!deployment||result||!occupied(s)||ids.empty()||ids.size()>40||!Order::Fits(target,board()))return false;
        for(size_t i=0;i<ids.size();++i){
            auto* u=find(ids[i]);
            if(!u||u->seat!=s||!u->active()||std::find(ids.begin(),ids.begin()+i,ids[i])!=ids.begin()+i)return false;
        }
        Point mid{};for(int id:ids){auto* u=find(id);mid.X+=u->pos.X;mid.Y+=u->pos.Y;}
        mid.X/=ids.size();mid.Y/=ids.size();
        const auto z=setupBounds(s);
        for(int id:ids){
            auto* u=find(id);Point q{u->pos.X+target.X-mid.X,u->pos.Y+target.Y-mid.Y};
            const auto f=shape(selections[s].Group,u->type);
            if(!FCDeployment::FitsFootprint(z,q,f.half)||!terrainAllows(q,f))return false;
            for(auto& o:units)if(o.active()&&std::find(ids.begin(),ids.end(),o.id)==ids.end()&&
                FCDeployment::Overlap(q,f.half,o.pos,shape(selections[o.seat].Group,o.type).half))return false;
        }
        for(int id:ids){auto* u=find(id);u->pos.X+=target.X-mid.X;u->pos.Y+=target.Y-mid.Y;
            for(auto& rider:units)if(rider.riderOf==id)rider.pos=u->pos;}
        ready&=~(1<<s);return true;
    }
