/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
/*
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation;
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

#include "ns3/core-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/network-module.h"
#include "ns3/applications-module.h"
#include "ns3/mobility-module.h"
#include "ns3/csma-module.h"
#include "ns3/internet-module.h"
#include "ns3/yans-wifi-helper.h"
#include "ns3/ssid.h"
#include "ns3/yans-error-rate-model.h"
#include "ns3/wifi-mac-header.h"
#include "ns3/wifi-net-device.h"
#include "ns3/wifi-phy.h"
#include "ns3/regular-wifi-mac.h"

using namespace ns3;

class LinkStats {
  public:
    Mac48Address source;   
    Mac48Address destination;
    double psrAvg = 0.0;
    double samples = 0.0;
    double signalAvg = 0.0;
    double noiseAvg = 0.0;
    LinkStats (Mac48Address src, Mac48Address dst){
      source = src;
      destination = dst;
    }
    void addSample (double signal, double noise, double psr){
      samples++;
      signalAvg += ((signal - signalAvg) / samples);
      noiseAvg += ((noise - noiseAvg) / samples);
      psrAvg += ((psr - psrAvg) / samples);
    }

    double getSNR (){
      return signalAvg - noiseAvg;
    }
    void print (std::ostream &os) {
      os << source << " -> " << destination << " SignalAvg: " << signalAvg << " NoiseAvg: " << noiseAvg << " SNR: " << getSNR() << " PSR:" << psrAvg << " ETX: " << (1.0/psrAvg) << " SAMPLES: " << samples << std::endl;
    }
};

NS_LOG_COMPONENT_DEFINE ("ThirdScriptExample"); 

void
CourseChange (std::string context, Ptr<const MobilityModel> model)
{
  Vector position = model->GetPosition ();
  NS_LOG_UNCOND (context <<
    " x = " << position.x << ", y = " << position.y);
}

// Global variables for use in callbacks.
//double g_signalDbmAvg [] = {0.0,0.0,0.0};
//double g_noiseDbmAvg [] = {0.0,0.0,0.0};
//uint32_t g_samples [] = {0,0,0};

std::map<std::string, LinkStats> linksStats;

void MonitorPacketTxLoss(Ptr<const Packet> packet){
  NS_LOG_UNCOND ("Packet Loss During Transmission!!");
  std::cout << "Packet Loss During Transmission!!" << std::endl;
} 

 uint32_t
 ContextToNodeId (std::string context)
 {
   std::string sub = context.substr (10);
   uint32_t pos = sub.find ("/Device");
   return atoi (sub.substr (0, pos).c_str ());
 }

 void
 CwTrace (std::string context, uint32_t oldVal, uint32_t newVal)
 {
   std::cout << "CW time=" << Simulator::Now () << " node=" << ContextToNodeId (context) << " val=" << newVal << std::endl;
 }
 
  double boff_samples = 0.0;
  double boff_Avg = 0.0;
 void
 BackoffTrace (std::string context, uint32_t newVal)
 {
   std::cout << "Backoff time=" << Simulator::Now () << " node=" << ContextToNodeId (context) << " val=" << newVal << std::endl;
   boff_samples++;
   boff_Avg += ((newVal - boff_Avg) / boff_samples);
 }
 void
 PhyTxTrace (std::string context, Ptr<const Packet> p, double txPowerW)
 {
   std::cout << "PHY-TX-START time=" << Simulator::Now () << " node=" << ContextToNodeId (context) << " size=" << p->GetSize () << " " << txPowerW << std::endl;
 }
 
 void
 PhyTxDoneTrace (std::string context, Ptr<const Packet> p)
 {
   std::cout << "PHY-TX-END time=" << Simulator::Now () << " node=" << ContextToNodeId (context) << " " << p->GetSize () << std::endl;
 }

void MonitorSniffRx (Ptr<const Packet> packet,
                     uint16_t channelFreqMhz,
                     WifiTxVector txVector,
                     MpduInfo aMpdu,
                     SignalNoiseDbm signalNoise,
                     uint16_t staId)

{
  //packet->Print(std::cout);
  //std::cout << "" << std::endl; 
  //staId = 0;
  //g_samples[staId]++;
  //g_signalDbmAvg[staId] += ((signalNoise.signal - g_signalDbmAvg[staId]) / g_samples[staId]);
  //g_noiseDbmAvg[staId] += ((signalNoise.noise - g_noiseDbmAvg[staId]) / g_samples[staId]);
  //std::cout << ber << std::endl; 

  WifiMacHeader header;
  packet->PeekHeader(header);
  Mac48Address dest = header.GetAddr1 ();
  Mac48Address source = header.GetAddr2 ();
  
  Ptr <YansErrorRateModel> yans = CreateObject<YansErrorRateModel> ();
  double snrLinear = std::pow (10.0, (signalNoise.signal-signalNoise.noise) / 10.0);
  double psr = yans->GetChunkSuccessRate(WifiMode ("HtMcs7"), txVector, snrLinear, packet->GetSize ()*8);
  
  if (source != Mac48Address("00:00:00:00:00:00") && dest != Mac48Address("FF:FF:FF:FF:FF:FF")){
    std::stringstream idstream;
    idstream << source << "-" << dest;
    std::string id = idstream.str();
    if(linksStats.count(id)){
      linksStats.at(id).addSample(signalNoise.signal,signalNoise.noise,psr);
    } else {
      LinkStats stats (source,dest);
      stats.addSample(signalNoise.signal,signalNoise.noise,psr);
      //stats.print(std::cout);
      linksStats.insert(std::make_pair(id,stats));
    }
  }
  //std::cout << "CALLBACK - " << source << " -> " << dest << " - TX-MODE: " << txVector.GetMode () << " | SNR: " << snrLinear << " (" << 10.0*log10(snrLinear) << " db)" << " | NBITS: " << packet->GetSize ()*8 << " | BER: " << ber << std::endl;
  
}


int 
main (int argc, char *argv[])
{
  Packet::EnablePrinting ();
  //Packet::EnableChecking ();
  bool verbose = true;
  uint32_t nWifi = 3;
  bool tracing = false;
  uint32_t packetSize = 1000; // bytes
  uint32_t port = 9;
  double numberOfPairs = 3;
  double simulationTime = 10; //simulation time in seconds
  double distance = 5;
  bool adhocMode = false;
  std::__cxx11::string interval = "1.000";

  CommandLine cmd (__FILE__);
  cmd.AddValue ("nWifi", "Number of wifi STA devices", nWifi);
  cmd.AddValue ("verbose", "Tell echo applications to log if true", verbose);
  cmd.AddValue ("tracing", "Enable pcap tracing", tracing);
  cmd.AddValue ("adhoc", "Use ad-hoc mode", adhocMode);
  cmd.AddValue ("distance", "Distance between nodes", distance);
  cmd.AddValue ("packetSize", "size of application packet sent", packetSize);
  cmd.AddValue ("interval", "interval between packets (s)", interval);
  cmd.AddValue ("simulationTime", "Simulation time in seconds", simulationTime);
  cmd.AddValue ("numberOfPairs", "Number of Pairs (STA+AP)", numberOfPairs);  

  cmd.Parse (argc,argv);

  // The underlying restriction of 18 is due to the grid position
  // allocator's configuration; the grid layout will exceed the
  // bounding box if more than 18 nodes are provided.
  if (nWifi > 18)
    {
      std::cout << "nWifi should be 18 or less; otherwise grid layout exceeds the bounding box" << std::endl;
      return 1;
    }

  if (verbose)
    {
      LogComponentEnable ("UdpEchoClientApplication", LOG_LEVEL_INFO);
      LogComponentEnable ("UdpEchoServerApplication", LOG_LEVEL_INFO);
      
    }

  NodeContainer wifiStaNodes;
  wifiStaNodes.Create (numberOfPairs);
  NodeContainer wifiApNodes;
  wifiApNodes.Create (numberOfPairs);

  YansWifiChannelHelper channel = YansWifiChannelHelper::Default ();
  YansWifiPhyHelper phy;
  phy.SetChannel (channel.Create ());
  phy.SetPcapDataLinkType (WifiPhyHelper::DLT_IEEE802_11_RADIO);
  phy.SetErrorRateModel ("ns3::YansErrorRateModel");

  Ptr<RateErrorModel> em = 
     CreateObjectWithAttributes<RateErrorModel> ("ErrorRate", DoubleValue(0.49), "ErrorUnit", StringValue ("ERROR_UNIT_PACKET"));

  WifiHelper wifi;
  //wifi.EnableLogComponents ();
  if (verbose)
    {
      //wifi.EnableLogComponents ();  // Turn on all Wifi logging
    }
  //wifi.SetRemoteStationManager ("ns3::AarfWifiManager");
  //wifi.SetStandard (WIFI_STANDARD_80211b);
  wifi.SetStandard (WIFI_STANDARD_80211g);
  //wifi.SetStandard (WIFI_STANDARD_80211n_2_4GHZ);
  // HtMcs7 - DataRate: 65 Mbps

   wifi.SetRemoteStationManager ("ns3::ConstantRateWifiManager",
                                 "DataMode", StringValue ("ErpOfdmRate54Mbps"),
                                 "ControlMode", StringValue ("ErpOfdmRate6Mbps"));
  //wifi.SetRemoteStationManager ("ns3::ConstantRateWifiManager",
  //                               "DataMode", StringValue ("HtMcs7"),
  //                               "ControlMode", StringValue ("HtMcs0"));
  //wifi.SetRemoteStationManager ("ns3::ConstantRateWifiManager",
  //                               "DataMode", StringValue ("DsssRate11Mbps"),
  //                               "ControlMode", StringValue ("DsssRate11Mbps"));


  NetDeviceContainer staDevices;
  NetDeviceContainer apDevices;

  if(adhocMode){
    WifiMacHelper mac;
    mac.SetType ("ns3::AdhocWifiMac");
    staDevices = wifi.Install (phy, mac, wifiStaNodes);
    apDevices = wifi.Install (phy, mac, wifiApNodes);
  } else {
    //NetDeviceContainer staDevices;
    for (int i = 0; i < numberOfPairs; i++) {
      WifiMacHelper mac;
      std::string ssidName = "ns-3-ssid-";
      ssidName.append(std::to_string(i));
      Ssid ssid = Ssid (ssidName);
      mac.SetType ("ns3::StaWifiMac",
                  "Ssid", SsidValue (ssid),
                  "ActiveProbing", BooleanValue (true));
      
      staDevices.Add(wifi.Install (phy, mac, wifiStaNodes.Get(i)));

      if (i > 0){
        Ptr<NetDevice> device = wifiStaNodes.Get(i)->GetDevice(0);
        Ptr<WifiNetDevice> wifiDevice = DynamicCast<WifiNetDevice> (device);
        Ptr<WifiPhy> wifiPhy = wifiDevice->GetPhy();
        wifiPhy->SetOffMode();
        Simulator::Schedule(Seconds(i), &WifiPhy::ResumeFromOff, wifiPhy);
      }
    }

    // NetDeviceContainer apDevices;
    for (int i = 0; i < numberOfPairs; i++) {
      WifiMacHelper mac;
      std::string ssidName = "ns-3-ssid-";
      ssidName.append(std::to_string(i));
      Ssid ssid = Ssid (ssidName);
      mac.SetType ("ns3::ApWifiMac",
                  "Ssid", SsidValue (ssid), "BeaconGeneration", BooleanValue(false));

      apDevices.Add(wifi.Install (phy, mac, wifiApNodes.Get(i)));
    }
  }
  //Config::Set ("/NodeList/*/DeviceList/*/$ns3::WifiNetDevice/Phy/PostReceptionErrorModel", PointerValue (em));
  
  //for (u_int32_t i = 0; i < wifiStaNodes.GetN(); i++) {
  //  Ptr<NetDevice> device = wifiStaNodes.Get(i)->GetDevice(0);
  //  Ptr<WifiNetDevice> wifiDevice = DynamicCast<WifiNetDevice> (device);
  //  Ptr<WifiPhy> wifiPhy = wifiDevice->GetPhy();
  //  Ptr<ns3::WifiMac> wifiMac = wifiDevice->GetMac();
  //  Ptr<RegularWifiMac> rmac = DynamicCast<RegularWifiMac> (wifiMac);
  //  rmac->SetShortSlotTimeSupported(false);
  //  std::cout << rmac->GetShortSlotTimeSupported() << std::endl;
  //  wifiPhy->SetSlot(MicroSeconds(20));
  //  wifiPhy->SetSifs(MicroSeconds(10));
  //  wifiPhy->SetPifs(MicroSeconds(30));
  //  std::cout << "Slot: " << wifiPhy->GetSlot() << " SIFS: " << wifiPhy->GetSifs() << " Pifs: " << wifiPhy->GetPifs() << " AckTx" << wifiPhy->GetAckTxTime () << std::endl; 
  //}


  MobilityHelper mobility;

  mobility.SetPositionAllocator ("ns3::GridPositionAllocator",
                                 "MinX", DoubleValue (0.0),
                                 "MinY", DoubleValue (0.0),
                                 "DeltaX", DoubleValue (distance),
                                 "DeltaY", DoubleValue (distance),
                                 "GridWidth", UintegerValue (3),
                                 "LayoutType", StringValue ("RowFirst"));

  mobility.SetMobilityModel ("ns3::ConstantPositionMobilityModel");
  mobility.Install (wifiStaNodes);  
  mobility.Install (wifiApNodes);

  InternetStackHelper stack;
  stack.Install (wifiApNodes);
  stack.Install (wifiStaNodes);

  Ipv4AddressHelper address;

  address.SetBase ("10.1.1.0", "255.255.255.0");
  Ipv4InterfaceContainer staNodeInterfaces;
  staNodeInterfaces = address.Assign (staDevices);
  Ipv4InterfaceContainer apNodeInterfaces;
  apNodeInterfaces = address.Assign (apDevices);

  UdpServerHelper server (port);

  ApplicationContainer serverApps = server.Install (wifiApNodes);
  serverApps.Start (Seconds (1.0 + numberOfPairs));
  serverApps.Stop (Seconds (simulationTime + 1.0 + numberOfPairs));

  for (uint32_t i=0; i < apNodeInterfaces.GetN(); i++){
    UdpClientHelper client (apNodeInterfaces.GetAddress(i), port);
    client.SetAttribute ("MaxPackets", UintegerValue (4294967295u));
    client.SetAttribute ("Interval", TimeValue (Time (interval))); //packets/s
    client.SetAttribute ("PacketSize", UintegerValue (packetSize)); //bytes

    ApplicationContainer clientApps = client.Install (wifiStaNodes.Get(i));
    clientApps.Start (Seconds (1.0 + numberOfPairs));
    clientApps.Stop (Seconds (simulationTime + 1.0 + numberOfPairs));

    float rate = ((packetSize * 8) / std::stod(interval)) / 1000000.0;
    std::cout << "Setting flow of node " << i << " " << staNodeInterfaces.GetAddress(i) << "->" << apNodeInterfaces.GetAddress(i) << " - UDP Rate:" << rate << " Mbps" << std::endl;
     
  }

  Config::ConnectWithoutContext ("/NodeList/*/DeviceList/*/Phy/MonitorSnifferRx", MakeCallback (&MonitorSniffRx));

  Config::ConnectWithoutContext ("/NodeList/*/DeviceList/*/Phy/PhyTxDrop",MakeCallback(&MonitorPacketTxLoss));

  // Trace CW evolution
  //Config::Connect ("/NodeList/*/DeviceList/*/$ns3::WifiNetDevice/Mac/$ns3::RegularWifiMac/Txop/CwTrace", MakeCallback (&CwTrace));
  // Trace backoff evolution
 //Config::Connect ("/NodeList/*/DeviceList/*/$ns3::WifiNetDevice/Mac/$ns3::RegularWifiMac/Txop/BackoffTrace", MakeCallback (&BackoffTrace));
  // Trace PHY Tx start events
  //Config::Connect ("/NodeList/*/DeviceList/*/$ns3::WifiNetDevice/Phy/$ns3::WifiPhy/PhyTxBegin", MakeCallback (&PhyTxTrace));
  // Trace PHY Tx end events
  //Config::Connect ("/NodeList/*/DeviceList/*/$ns3::WifiNetDevice/Phy/$ns3::WifiPhy/MonitorSnifferRx", MakeCallback (&PhyTxDoneTrace));

  Ipv4GlobalRoutingHelper::PopulateRoutingTables ();

  Simulator::Stop (Seconds (simulationTime + 1.0 + numberOfPairs));

  if (tracing == true)
    {
      phy.EnablePcapAll ("wifi", false);
    }

  // iterate our nodes and print their position.
  for (NodeContainer::Iterator j = wifiStaNodes.Begin (); j != wifiStaNodes.End (); ++j)
     {
       Ptr<Node> object = *j;
       Ptr<MobilityModel> position = object->GetObject<MobilityModel> ();
       NS_ASSERT (position != 0);
       Vector pos = position->GetPosition ();
       std::cout << "STA NodeID:" << object->GetId () << " x=" << pos.x << ", y=" << pos.y << ", z=" << pos.z << std::endl;
     }
  for (NodeContainer::Iterator j = wifiApNodes.Begin (); j != wifiApNodes.End (); ++j)
     {
       Ptr<Node> object = *j;
       Ptr<MobilityModel> position = object->GetObject<MobilityModel> ();
       NS_ASSERT (position != 0);
       Vector pos = position->GetPosition ();
       std::cout << "AP NodeID:" << object->GetId () << " x=" << pos.x << ", y=" << pos.y << ", z=" << pos.z << std::endl;
     }

  Simulator::Run ();

  for (int i = 0; i < numberOfPairs; i++) {
    //Get and print results
    uint64_t totalPacketsThrough = DynamicCast<UdpServer> (serverApps.Get (i))->GetReceived ();
    uint32_t totalPacketsLosts = DynamicCast<UdpServer> (serverApps.Get (i))->GetLost ();
    double throughput = totalPacketsThrough * packetSize * 8 / (simulationTime * 1000000.0); //Mbit/s
    std::cout << "Throughput: " << throughput << " Mbit/s (" << totalPacketsThrough << " Pckts Delivered / " << totalPacketsLosts << " Lost)" << std::endl;
  }

  //std::cout << "Backoff AvG:" << boff_Avg << std::endl;

  //std::cout << "Signal: " << g_signalDbmAvg[0] << " Noise: " << g_noiseDbmAvg[0] <<
  //          " SNR: " << (g_signalDbmAvg[0] - g_noiseDbmAvg[0]) << std::endl;

  std::map<std::string, LinkStats>::iterator it;
  for (it = linksStats.begin(); it != linksStats.end(); it++)
  {
    // it->first    // key
    it->second.print(std::cout);   // value print 
  }

  Simulator::Destroy ();
  return 0;
}
