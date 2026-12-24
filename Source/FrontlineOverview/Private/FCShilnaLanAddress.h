#pragma once
// Windows IP Helper SDK types must be visible to the caller. OS route lookup only; no probes.
namespace FCShilnaLanAddress
{
inline unsigned IPv4(unsigned A,unsigned B,unsigned C,unsigned D)
{
    return (A<<24)|(B<<16)|(C<<8)|D;
}
inline unsigned Value(const SOCKADDR_INET& Addr)
{
    const auto& X=Addr.Ipv4.sin_addr.S_un.S_un_b;
    return IPv4(X.s_b1,X.s_b2,X.s_b3,X.s_b4);
}
inline bool ValidHost(unsigned IP)
{
    const unsigned A=IP>>24;
    return A!=0 && A!=127 && A<224;
}
inline unsigned Mask(unsigned Length) { return Length ? 0xFFFFFFFFu<<(32-Length) : 0u; }
inline bool UsableInSubnet(unsigned IP,unsigned Length)
{
    if(Length>=31)return true; // /31 point-to-point links have two usable addresses.
    const unsigned HostMask=~Mask(Length), Host=IP&HostMask;
    return Host!=0 && Host!=HostMask;
}
inline bool Permitted(unsigned Peer,unsigned Source,unsigned SourceLength,unsigned RouteNet,
    unsigned RouteLength,bool OnLink,bool IsTunnel,bool HasLocalGateway=false)
{
    if(!ValidHost(Peer)||!ValidHost(Source)||SourceLength>32||RouteLength>32||
        RouteLength<2||(Peer&Mask(RouteLength))!=(RouteNet&Mask(RouteLength))||
        !UsableInSubnet(Peer,RouteLength))return false;
    const bool InAttachedSubnet=SourceLength>=2 &&
        (Peer&Mask(SourceLength))==(Source&Mask(SourceLength));
    if(InAttachedSubnet&&!UsableInSubnet(Peer,SourceLength))return false;
    if(OnLink && InAttachedSubnet)return true;
    // A P2P/virtual VPN can number its own endpoint /32, then route peer prefixes separately.
    // Reject broad transit routes (including split-default /1) even through a VPN.
    // A public /24 routed via a commercial split VPN can still be the general internet.
    // Outside the attached subnet only admit an explicit adjacent peer, or a routed internal range.
    if(!IsTunnel&&!HasLocalGateway)return false;
    if(IsTunnel && OnLink && RouteLength==32)return true;
    const unsigned A=Peer>>24,B=(Peer>>16)&255u;
    return (A==100&&B>=64&&B<=127&&RouteLength>=10) ||
           (A==10&&RouteLength>=8) || (A==172&&B>=16&&B<=31&&RouteLength>=12) ||
           (A==192&&B==168&&RouteLength>=16);
}
inline bool Available(unsigned char A,unsigned char B,unsigned char C,unsigned char D)
{
    const unsigned Peer=IPv4(A,B,C,D);
    if(!ValidHost(Peer))return false;
    SOCKADDR_INET Dest{},Source{};
    Dest.Ipv4.sin_family=AF_INET;
    auto& Octets=Dest.Ipv4.sin_addr.S_un.S_un_b;
    Octets.s_b1=A;Octets.s_b2=B;Octets.s_b3=C;Octets.s_b4=D;
    MIB_IPFORWARD_ROW2 Route{};
    if(::GetBestRoute2(nullptr,0,nullptr,&Dest,0,&Route,&Source)!=NO_ERROR||
        Source.si_family!=AF_INET||Route.DestinationPrefix.Prefix.si_family!=AF_INET||
        Route.NextHop.si_family!=AF_INET)return false;
    MIB_IF_ROW2 Nic{};
    Nic.InterfaceLuid=Route.InterfaceLuid;
    if(::GetIfEntry2(&Nic)!=NO_ERROR||Nic.OperStatus!=IfOperStatusUp||Nic.Type==IF_TYPE_SOFTWARE_LOOPBACK)return false;
    MIB_UNICASTIPADDRESS_ROW Own{};
    ::InitializeUnicastIpAddressEntry(&Own);
    Own.InterfaceLuid=Route.InterfaceLuid;Own.Address=Source;
    if(::GetUnicastIpAddressEntry(&Own)!=NO_ERROR)return false;
    const bool IsTunnel=Nic.Type==IF_TYPE_TUNNEL || Nic.Type==IF_TYPE_PPP ||
        (Nic.Type==IF_TYPE_ETHERNET_CSMACD && !Nic.InterfaceAndOperStatusFlags.HardwareInterface);
    const unsigned Src=Value(Source), Gateway=Value(Route.NextHop), Bits=Own.OnLinkPrefixLength;
    const bool LocalGateway=Bits>=2 && Bits<=32 && ValidHost(Gateway) && Gateway!=Src &&
        (Gateway&Mask(Bits))==(Src&Mask(Bits)) && UsableInSubnet(Gateway,Bits);
    return Permitted(Peer,Src,Bits,Value(Route.DestinationPrefix.Prefix),
        Route.DestinationPrefix.PrefixLength,Gateway==0,IsTunnel,LocalGateway);
}
}
