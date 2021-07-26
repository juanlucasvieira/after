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
#include <fstream>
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
#include "ns3/traffic-control-helper.h"
#include "ns3/traffic-control-layer.h"

using namespace ns3;

class Station {
  public:
    int id;
  Station (int sta_id){
      id = sta_id;
  }
};

class AccessPnt {
  public:
    int id, channel;
  AccessPnt (int ap_id, int ap_ch){
      id = ap_id;
      channel = ap_ch;
  }
};

class Flow {
  public:
    int originIndex, destIndex;
    uint32_t packetSize;
    std::__cxx11::string interval;
  Flow (int originNode, int destinationNode, uint32_t pcktSize, std::__cxx11::string packetInterval){
      originIndex = originNode;
      destIndex = destinationNode;
      packetSize = pcktSize;
      interval = packetInterval;
  }
};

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

    double getETX (){
      return (1.0/std::pow(psrAvg,2));
    }

    void print (std::ostream &os) {
      os << source << " -> " << destination << " SignalAvg: " << signalAvg << " NoiseAvg: " << noiseAvg << " SNR: " << getSNR() << " PSR:" << psrAvg << " ETX: " << getETX() << " SAMPLES: " << samples << std::endl;
    }
};

NS_LOG_COMPONENT_DEFINE ("ThirdScriptExample"); 

uint32_t packetSize;
std::string dataTxMode = "HtMcs7";

std::map<std::string, LinkStats> linksStats;

std::list<Station> stas_list;
std::list<AccessPnt> aps_list;
std::list<Flow> flows_list;


void MonitorSniffRx (Ptr<const Packet> packet,
                     uint16_t channelFreqMhz,
                     WifiTxVector txVector,
                     MpduInfo aMpdu,
                     SignalNoiseDbm signalNoise,
                     uint16_t staId)

{
  Ptr<Packet> pCopy = packet->Copy();

  WifiMacHeader header;
  pCopy->RemoveHeader(header);
  Mac48Address dest = header.GetAddr1 ();
  Mac48Address source = header.GetAddr2 ();

  if(header.IsAck()){ //If it is an ACK, return
    return;
  }
  LlcSnapHeader llcHeader;
  pCopy->RemoveHeader (llcHeader);
  if (llcHeader.GetType () != 0x0800) { //If not a IP packet, return
    return;
  }

  //std::cout << "PREAMBLE: " << txVector.GetPreambleType () << " | TX MODE:" << WifiPhy::GetPhyHeaderMode(txVector) << " | PHY+Header Duration:" << WifiPhy::CalculatePhyPreambleAndHeaderDuration(txVector) << " | PHY Preamble Duration:" << WifiPhy::GetPhyPreambleDuration(txVector) << " | PHY HEADER Duration:" << WifiPhy::GetPhyHeaderDuration(txVector) << std::endl;
  
  //WifiPhy::CalculateTxDuration(packet->GetSize, txVector,

  //pCopy->Print(std::cout); //Print packet
  //std::cout << std::endl;
  
  Ptr <YansErrorRateModel> yans = CreateObject<YansErrorRateModel> ();
  double snrLinear = std::pow (10.0, (signalNoise.signal-signalNoise.noise) / 10.0);
  //double psr = yans->GetChunkSuccessRate(WifiMode ("HtMcs7"), txVector, snrLinear, packet->GetSize ()*8);
  double psr = yans->GetChunkSuccessRate(WifiMode ("HtMcs7"), txVector, snrLinear, packetSize);
  
  if (source != Mac48Address("00:00:00:00:00:00") && dest != Mac48Address("FF:FF:FF:FF:FF:FF") && txVector.GetMode () == WifiMode(dataTxMode)){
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
    //std::cout << "CALLBACK - " << source << " -> " << dest << " - TX-MODE: " << txVector.GetMode () << " | SNR: " << snrLinear << " (" << 10.0*log10(snrLinear) << " db)" << " | NBITS: " << packet->GetSize ()*8 << " | PSR: " << psr << std::endl;
  }
  //std::cout << "CALLBACK - " << source << " -> " << dest << " - TX-MODE: " << txVector.GetMode () << " | SNR: " << snrLinear << " (" << 10.0*log10(snrLinear) << " db)" << " | NBITS: " << packet->GetSize ()*8 << " | PSR: " << psr << std::endl;
  
}

void EnableSniffing (int nodeId)
{
  std::stringstream stream;
  stream << "/NodeList/"<< nodeId << "/DeviceList/0/Phy/MonitorSnifferRx";
  Config::ConnectWithoutContext (stream.str(), MakeCallback (&MonitorSniffRx));
}

void DisableSniffing (int nodeId)
{
  std::stringstream stream;
  stream << "/NodeList/"<< nodeId << "/DeviceList/0/Phy/MonitorSnifferRx";
  Config::DisconnectWithoutContext (stream.str(), MakeCallback (&MonitorSniffRx));
}

int ParseTopologyFile (std::string filename){
  std::map<int, std::string> node_index_map;
  std::cout << filename << std::endl;
  std::ifstream infile;
  infile.open( filename );
  if(!infile){
    std::cerr << "Error: file could not be opened" << std::endl;
    exit(1);
  }

  int parser_state = 0;
  std::string line;
  while (std::getline(infile, line))
  {
    //std::cout << line << std::endl;
    if (line == "stations") parser_state = 1;
    else if (line == "aps") parser_state = 2;
    else if (line == "flows") parser_state = 3;
    else {
      std::istringstream iss(line);
      switch (parser_state){
        case 1: // STA
          int sta_id;
          if ((iss >> sta_id )) {
                if(node_index_map.count(sta_id) > 0){
                  std::cerr << "Node already defined! - Line: " << line << std::endl;
                  exit(-1);
                } else {
                  node_index_map.insert(std::make_pair(sta_id,"sta"));
                  Station sta (sta_id);
                  stas_list.push_back(sta);
                  std::cout << "STA - ID: " << sta.id << std::endl;
                }
          } else {
            std::cerr << "Expected STA information! <sta_id> - Line: " << line << std::endl;
            exit(-1);
          }
          break;
        case 2: // AP
          int ap_id, ap_channel;
          if ((iss >> ap_id >> ap_channel)) {
                if(node_index_map.count(ap_id) > 0){
                  std::cerr << "Node already defined! - Line: " << line << std::endl;
                  exit(-1);
                } else {
                  node_index_map.insert(std::make_pair(ap_id,"ap"));
                  AccessPnt ap (ap_id, ap_channel);
                  aps_list.push_back(ap);
                  std::cout << "AP - ID: " << ap_id << " Channel: " << ap_channel << std::endl;
                }
          } else {
            std::cerr << "Expected AP information! <ap_id> <ap_channel> - Line: " << line << std::endl;
            exit(-1);
          }
          break;
        case 3: //Flows
          int origin, dest;
          uint32_t pckt_size;
          std::__cxx11::string interval;
          if ((iss >> origin >> dest >> pckt_size >> interval)) { 
                if (origin == dest){
                  std::cerr << "Error: Origin and Destination are the same node" << std::endl;
                  exit(1);
                }
                if (node_index_map.count(origin) == 0){
                  std::cerr << "Error: Origin node not described in station section - Line: " << line << std::endl;
                  exit(1);
                }
                if (node_index_map.count(dest) == 0){
                  std::cerr << "Error: Destination node not described in access point section - Line: " << line << std::endl;
                  exit(1);
                }
                auto it = node_index_map.find(origin);
                if (it->second != "sta"){
                  std::cerr << "Error: Origin must be an station!- Line: " << line << std::endl;
                  exit(1);
                }
                it = node_index_map.find(dest);
                if (it->second != "ap"){
                  std::cerr << "Error: Destination must be an access point!- Line: " << line << std::endl;
                  exit(1);
                }
                Flow f (origin, dest, pckt_size, interval);
                flows_list.push_back(f);
                std::cout << "Flow - Source:" << origin << " Destination:" << dest << " Pct Size:" << pckt_size << " Interval:" << interval << std::endl;
          } else {
            std::cerr << "Expected flow configuration! <src> <dst> <packet_size> <packet_interval> - Line: " << line << std::endl;
            exit(-1);
          }
          break;
      }
    }
  }
  for (u_int i=0; i < node_index_map.size(); i++)
  {
    if(node_index_map.count(i) == 0){
      std::cerr << "Error: Node indexes must be sequential!" << std::endl;
      exit(-1);
    }
  }
  return (int) node_index_map.size();
}

Ipv4InterfaceContainer assignIpAddress(std::string base, Ptr<NetDevice> device, int node_index){
  NS_LOG_INFO ("Specifically Assign an IPv4 Address.");
  Ptr<Node> node = device->GetNode ();
    
  Ptr<Ipv4> ipv4proto = node->GetObject<Ipv4> ();
  int32_t ifIndex = 0;
  ifIndex = ipv4proto->GetInterfaceForDevice (device);
  if (ifIndex == -1)
  {
    ifIndex = ipv4proto->AddInterface (device);
  }
  std::stringstream idstream;
  idstream << base << node_index + 1;
  std::string ip = idstream.str();
  Ipv4InterfaceAddress ipv4Addr = Ipv4InterfaceAddress (Ipv4Address (ip.c_str()), Ipv4Mask ("/24"));
  ipv4proto->AddAddress (ifIndex, ipv4Addr);
  ipv4proto->SetMetric (ifIndex, 1);
  ipv4proto->SetUp (ifIndex);

  Ipv4InterfaceContainer nodeInterface;
  nodeInterface.Add(ipv4proto, ifIndex);

  Ptr<TrafficControlLayer> tc = node->GetObject<TrafficControlLayer> ();
  if (tc && DynamicCast<LoopbackNetDevice> (device) == 0 && tc->GetRootQueueDiscOnDevice (device) == 0) {
    Ptr<NetDeviceQueueInterface> ndqi = device->GetObject<NetDeviceQueueInterface> ();
    if (ndqi) {
        std::size_t nTxQueues = ndqi->GetNTxQueues ();
        NS_LOG_LOGIC ("Installing default traffic control configuration (" << nTxQueues << " device queue(s))");
        TrafficControlHelper tcHelper = TrafficControlHelper::Default (nTxQueues);
        tcHelper.Install (device);
      }
  }
  return nodeInterface;
}

Ptr<WifiPhy> getWifiPhyOfNode(Ptr<Node> n, int phy_index){
  Ptr<NetDevice> device = n->GetDevice(phy_index);
  Ptr<WifiNetDevice> wifiDevice = DynamicCast<WifiNetDevice> (device);
  Ptr<WifiPhy> wifiPhy = wifiDevice->GetPhy();
  return wifiPhy;
}

void printNodePositions(NodeContainer wifiNodes){
  // iterate our nodes and print their position.
  for (NodeContainer::Iterator j = wifiNodes.Begin (); j != wifiNodes.End (); ++j) {
       Ptr<Node> object = *j;
       Ptr<MobilityModel> position = object->GetObject<MobilityModel> ();
       NS_ASSERT (position != 0);
       Vector pos = position->GetPosition ();
       std::cout << "Node " << object->GetId () + 1 << ": x=" << pos.x << ", y=" << pos.y << std::endl;// ", z=" << pos.z << std::endl;
  }
}

std::list<std::list<Flow>> buildCombinations(int sta_index, std::list<Flow> assoc_list){
  
  std::list<std::list<Flow>> combinations;
  for (std::list<AccessPnt>::iterator ap_it = aps_list.begin(); ap_it != aps_list.end(); ap_it++) {
    int i = 0;
    for (std::list<Flow>::iterator fit = flows_list.begin(); fit != flows_list.end(); fit++){
      if(i == sta_index){
        //std::cout << fit->originIndex << " -> " << ap_it->id <<  std::endl;
        Flow f (fit->originIndex, ap_it->id, fit->packetSize, fit->interval);
        assoc_list.push_back(f);
        break;
      }
      i++;
    }
    if(sta_index + 1 < (int) stas_list.size()){
      std::list<std::list<Flow>> comb_aux = buildCombinations(sta_index + 1, assoc_list);
      std::copy(comb_aux.begin(), comb_aux.end(), std::back_insert_iterator<std::list<std::list<Flow>>>(combinations));
      assoc_list.pop_back();
    } else {
      //std::cout << "" << std::endl;
      std::list<Flow> cmb;
      std::copy(assoc_list.begin(), assoc_list.end(), std::back_insert_iterator<std::list<Flow>>(cmb));
      //for (std::list<Flow>::iterator link_it = cmb.begin(); link_it != cmb.end(); link_it++) {
      //  std::cout << link_it->originIndex << " -> " << link_it->destIndex << " - " << link_it->interval << std::endl;
      //}
      assoc_list.pop_back();
      combinations.push_back(cmb);
    }
  }
  return combinations;
}

std::list<double> simulateTopology(int nodeNumber, std::list<Flow> flows, double distance, WifiStandard standardMode, std::string controlTxMode, bool tracing, bool verbose, double simulationTime) {

  std::list<double> results;
  std::__cxx11::string interval = "1.000";

  NodeContainer wifiNodes;
  wifiNodes.Create(nodeNumber);

  MobilityHelper mobility;
  mobility.SetPositionAllocator ("ns3::GridPositionAllocator",
                                 "MinX", DoubleValue (0.0),
                                 "MinY", DoubleValue (0.0),
                                 "DeltaX", DoubleValue (distance),
                                 "DeltaY", DoubleValue (distance),
                                 "GridWidth", UintegerValue (3),
                                 "LayoutType", StringValue ("RowFirst"));
  mobility.SetMobilityModel ("ns3::ConstantPositionMobilityModel");
  mobility.Install (wifiNodes);  
  printNodePositions(wifiNodes);


  YansWifiChannelHelper channel = YansWifiChannelHelper::Default ();
  YansWifiPhyHelper phy_helper;
  phy_helper.SetChannel (channel.Create ());
  phy_helper.SetPcapDataLinkType (WifiPhyHelper::DLT_IEEE802_11_RADIO);
  phy_helper.SetErrorRateModel ("ns3::YansErrorRateModel");

  WifiHelper wifi;
  wifi.SetStandard (standardMode);

  //wifi.SetStandard (WIFI_STANDARD_80211n_2_4GHZ);
  // HtMcs7 - DataRate: 65 Mbps
  //std::string controlTxMode = "HtMcs0";
  
  wifi.SetRemoteStationManager ("ns3::ConstantRateWifiManager",
                                 "DataMode", StringValue (dataTxMode),
                                 "ControlMode", StringValue (controlTxMode));

  NetDeviceContainer unifiedNetDevices;
  WifiMacHelper ad_hoc;
  ad_hoc.SetType ("ns3::AdhocWifiMac");
  unifiedNetDevices = wifi.Install (phy_helper, ad_hoc, wifiNodes);

   for (u_int32_t i = 0; i < wifiNodes.GetN(); i++) {
      Ptr<NetDevice> device = wifiNodes.Get(i)->GetDevice(0);
      Ptr<WifiNetDevice> wifiDevice = DynamicCast<WifiNetDevice> (device);
      Ptr<WifiPhy> wifiPhy = wifiDevice->GetPhy();
      Ptr<ns3::WifiMac> wifiMac = wifiDevice->GetMac();
      Ptr<RegularWifiMac> rmac = DynamicCast<RegularWifiMac> (wifiMac);
      wifiPhy->SetSlot(MicroSeconds(9));
   }

  NetDeviceContainer infraUnifiedNetDevices;

  WifiHelper wifiInfra;
  wifiInfra.SetStandard (standardMode);
  wifiInfra.SetRemoteStationManager ("ns3::ConstantRateWifiManager",
                                "DataMode", StringValue (dataTxMode),
                                "ControlMode", StringValue (controlTxMode));
  
  // #### AP CONFIG ####
  YansWifiChannelHelper ch2 = YansWifiChannelHelper::Default ();
  YansWifiPhyHelper infra_phy;
  infra_phy.SetChannel (ch2.Create ());
  infra_phy.SetPcapDataLinkType (WifiPhyHelper::DLT_IEEE802_11_RADIO);
  infra_phy.SetErrorRateModel ("ns3::YansErrorRateModel");
  for (std::list<AccessPnt>::iterator ap_it = aps_list.begin(); ap_it != aps_list.end(); ap_it++) {
    WifiMacHelper ap_mac;
    std::string ssidName = "ssid-ap-";
    ssidName.append(std::to_string(ap_it->id));
    Ssid ssid = Ssid (ssidName);
    ap_mac.SetType ("ns3::ApWifiMac","Ssid", SsidValue (ssid), "BeaconGeneration", BooleanValue(true));
    //ap_mac.SetType ("ns3::AdhocWifiMac");
    infraUnifiedNetDevices.Add(wifiInfra.Install (infra_phy, ap_mac, wifiNodes.Get(ap_it->id)));
    //std::cout << "Configuring AP " << ap_it->id << "  -  " << wifiNodes.Get(ap_it->id)->GetId() << std::endl;

    Ptr<NetDevice> device = wifiNodes.Get(ap_it->id)->GetDevice(1);
    Ptr<WifiNetDevice> wifiDevice = DynamicCast<WifiNetDevice> (device);
    Ptr<WifiPhy> wifiPhy = wifiDevice->GetPhy();
    wifiPhy->SetChannelNumber(ap_it->channel);
  }

  // #### STA CONFIG ####
  for (std::list<Flow>::iterator fit = flows.begin(); fit != flows.end(); fit++){
    WifiMacHelper sta_mac;
    std::string ssidName = "ssid-ap-";
    ssidName.append(std::to_string(fit->destIndex));
    Ssid ssid = Ssid (ssidName);
    sta_mac.SetType ("ns3::StaWifiMac", "Ssid", SsidValue (ssid), "ActiveProbing", BooleanValue (true));
    //sta_mac.SetType ("ns3::AdhocWifiMac");
    infraUnifiedNetDevices.Add(wifiInfra.Install (infra_phy, sta_mac, wifiNodes.Get(fit->originIndex)));

    Ptr<WifiPhy> wifiPhy = getWifiPhyOfNode(wifiNodes.Get(fit->originIndex),1);

    for (std::list<AccessPnt>::iterator ap_it = aps_list.begin(); ap_it != aps_list.end(); ap_it++) {
      if(ap_it->id == fit->destIndex){
        wifiPhy->SetChannelNumber(ap_it->channel);
      }
    }
    //wifiPhy->SetOffMode();
    //Simulator::Schedule(Seconds(end), &WifiPhy::ResumeFromOff, wifiPhy);

    //std::cout << "Configuring STA " << fit->originIndex << "  -  " << wifiNodes.Get(fit->originIndex)->GetId() << std::endl;
  }

  InternetStackHelper stack;
  stack.Install (wifiNodes);

  Ipv4AddressHelper address;
  address.SetBase ("10.1.1.0", "255.255.255.0");
  Ipv4InterfaceContainer nodesInterfaces;
  nodesInterfaces = address.Assign (unifiedNetDevices);

  double trafficTime = 5.0;
  double start = 0.0;
  double end = 0.0;

  u_int16_t udpPort = 5000;

  UdpServerHelper server (udpPort-1);
  ApplicationContainer serverApps;
  serverApps.Start (Seconds (0.0));

  std::map<std::string, ApplicationContainer> servers;
  for (uint32_t i=0; i < nodesInterfaces.GetN(); i++){
    for (uint32_t j=i+1; j < nodesInterfaces.GetN(); j++){
        UdpClientHelper client (nodesInterfaces.GetAddress(j), udpPort-1);
        client.SetAttribute ("MaxPackets", UintegerValue (4294967295u));
        client.SetAttribute ("Interval", TimeValue (Time (interval))); //packets/s
        client.SetAttribute ("PacketSize", UintegerValue (packetSize)); //bytes

        end = start + trafficTime;
        ApplicationContainer clientApps = client.Install (wifiNodes.Get(i));
        clientApps.Start (Seconds (start));
        clientApps.Stop (Seconds (end));

        Simulator::Schedule(Seconds(start), &EnableSniffing, j);
        Simulator::Schedule(Seconds(end), &DisableSniffing, j);

        //float rate = ((packetSize * 8) / std::stod(interval)) / 1000000.0;
        //std::cout << "Setting flow " << nodesInterfaces.GetAddress(i) << "->" << nodesInterfaces.GetAddress(j) << " - UDP Rate:" << rate << " Mbps " 
        //<< "Start: " << start << " End: " << end << std::endl;
        start = end;
    }
  }

  serverApps.Stop (Seconds (end));
  serverApps.Add(server.Install (wifiNodes));

  // Keeps STA/AP WNICs off until the end of Link Statistics collecion.
  for (u_int i = 0; i < wifiNodes.GetN() ; i++){
    Ptr<WifiPhy> wifiPhy = getWifiPhyOfNode(wifiNodes.Get(i),1);
    wifiPhy->SetOffMode();
    Simulator::Schedule(Seconds(end), &WifiPhy::ResumeFromOff, wifiPhy); 
  }

  Ipv4InterfaceContainer infraNodesInterfaces;
  for (u_int i=0; i < wifiNodes.GetN(); i++){
    Ptr<Node> node = wifiNodes.Get(i);
    Ptr<Ipv4> ipv4 = node->GetObject<Ipv4> ();
    Ptr<NetDevice> device = node->GetDevice(1);
    infraNodesInterfaces.Add(assignIpAddress("10.1.2.",device,i));
  }

  Ipv4GlobalRoutingHelper::PopulateRoutingTables ();
      
  ApplicationContainer serverApps2phase;
  ApplicationContainer clientApps2phase;

  std::cout << "### SECOND PHASE ###" << std::endl;

  for (std::list<Flow>::iterator fit = flows.begin(); fit != flows.end(); fit++)
  {
    UdpServerHelper server2phase (fit->originIndex+1);
    serverApps2phase.Add(server2phase.Install (wifiNodes.Get(fit->destIndex)));
    
    UdpClientHelper client (infraNodesInterfaces.GetAddress(fit->destIndex), fit->originIndex+1);
    client.SetAttribute ("MaxPackets", UintegerValue (4294967295u));
    client.SetAttribute ("Interval", TimeValue (Time (fit->interval))); //packets/s
    client.SetAttribute ("PacketSize", UintegerValue (fit->packetSize)); //bytes
    clientApps2phase.Add(client.Install (wifiNodes.Get(fit->originIndex)));

    float rate = ((fit->packetSize * 8) / std::stod(fit->interval)) / 1000000.0;
    std::cout << "Setting UDP flow: " << infraNodesInterfaces.GetAddress(fit->originIndex) << "->" << infraNodesInterfaces.GetAddress(fit->destIndex) << " - Rate:" << rate << " Mbps" << std::endl;
  }

  serverApps2phase.Start (Seconds (end + 5));
  serverApps2phase.Stop (Seconds (end + 5 + simulationTime));
  clientApps2phase.Start (Seconds (end + 5));
  clientApps2phase.Stop (Seconds (end + 5 + simulationTime));

  Simulator::Stop (Seconds (end + 100 + simulationTime));

  if (tracing == true) infra_phy.EnablePcapAll ("wifi", true);

  Simulator::Run();

  std::cout << "Topology Link Statistics: " << std::endl;
  for (std::map<std::string, LinkStats>::iterator it = linksStats.begin(); it != linksStats.end(); it++) {
    // it->first    // key
    it->second.print(std::cout);   // value print 
  }
  
  std::cout << "Flow Throughput" << std::endl;
    for (std::list<Flow>::iterator fit = flows.begin(); fit != flows.end(); fit++) {
      Ptr<Node> serverNode = wifiNodes.Get(fit->destIndex);
      for (uint32_t i = 0; i < serverNode->GetNApplications() ; i++) {
        Ptr<UdpServer> udpServer = DynamicCast<UdpServer> (wifiNodes.Get(fit->destIndex)->GetApplication(i));
        if(udpServer){
          UintegerValue portNum;
          udpServer->GetAttribute("Port", portNum);
          if((int)portNum.Get() == fit->originIndex + 1){
            //std::cout << portNum.Get() << std::endl;
            uint64_t totalPacketsThrough = udpServer->GetReceived();
            uint32_t totalPacketsLosts = udpServer->GetLost ();
            double throughput = totalPacketsThrough * fit->packetSize * 8 / (simulationTime * 1000000.0); //Mbit/s
            results.push_back(throughput);
            std::cout << infraNodesInterfaces.GetAddress(fit->originIndex) << " -> " << infraNodesInterfaces.GetAddress(fit->destIndex) << ":" << (int)portNum.Get() << " Throughput: " << throughput << " Mbit/s (" << totalPacketsThrough << " Pckts Delivered / " << totalPacketsLosts << " Lost)" << std::endl;
          }
        }
      }
    }

  linksStats.clear();
  Simulator::Destroy ();
  return results;
}

int 
main (int argc, char *argv[])
{
  //Packet::EnablePrinting ();
  //Packet::EnableChecking ();
  bool verbose = true;
  bool tracing = false;
  bool combine = false;
  packetSize = 1000; // bytes
  //uint32_t port = 9;
  //double numberOfNodes = 3;
  double distance = 5;
  
  double simulationTime = 10;
  std::string filename;
  WifiStandard standardMode = WIFI_STANDARD_80211g;
  dataTxMode = "ErpOfdmRate54Mbps"; //DataRate: 54 Mbps
  //std::string controlTxMode = "ErpOfdmRate54Mbps";
  std::string controlTxMode = "ErpOfdmRate6Mbps";

  CommandLine cmd (__FILE__);
  cmd.AddValue ("verbose", "Tell echo applications to log if true", verbose);
  cmd.AddValue ("tracing", "Enable pcap tracing", tracing);
  cmd.AddValue ("distance", "Distance between nodes", distance);
  cmd.AddValue ("simulationTime", "Simulation Time in seconds", simulationTime);
  cmd.AddValue ("dataTxMode", "Data TX mode", dataTxMode);  
  cmd.AddValue ("flowFile", "Flow description file name", filename);
  cmd.AddValue ("combine", "Simulate all possible combinations for STAs and APs.", combine);

  cmd.Parse (argc, argv);

  // The underlying restriction of 18 is due to the grid position
  // allocator's configuration; the grid layout will exceed the
  // bounding box if more than 18 nodes are provided.
  if (verbose)
    {
      LogComponentEnable ("UdpEchoClientApplication", LOG_LEVEL_INFO);
      LogComponentEnable ("UdpEchoServerApplication", LOG_LEVEL_INFO);
    }

  int nodeNumber = ParseTopologyFile(filename);

  std::list<std::list<Flow>> allCombinations;

  if (combine){
    std::list<Flow> assoc_list;
    allCombinations = buildCombinations(0, assoc_list);
    for (std::list<std::list<Flow>>::iterator combination_it = allCombinations.begin(); combination_it != allCombinations.end(); combination_it++) {
      std::cout << "Combination:" << std::endl;
      for (std::list<Flow>::iterator link_it = combination_it->begin(); link_it != combination_it->end(); link_it++) {
        std::cout << link_it->originIndex << " -> " << link_it->destIndex << " - " << link_it->interval << std::endl;
      }
    }
  } else {
    allCombinations.push_back(flows_list);
  }

  double bestAggThroughput = 0;
  std::list<Flow> bestCombination;
  for (std::list<std::list<Flow>>::iterator combination_it = allCombinations.begin(); combination_it != allCombinations.end(); combination_it++) {
    double sumOfThroughputs = 0;
    std::list<double> flow_results = simulateTopology(nodeNumber, *combination_it, distance, standardMode, controlTxMode, tracing, verbose, simulationTime);
    int f = 0;
    for (std::list<double>::iterator it = flow_results.begin(); it != flow_results.end(); it++) {
      std::cout << "Flow " << f++ << ": " << *it << " Mbps" << std::endl;
      sumOfThroughputs += *it;
    }
    std::cout << "Aggregated Throughput:" << sumOfThroughputs << std::endl;
    if(sumOfThroughputs > bestAggThroughput){
      bestAggThroughput = sumOfThroughputs;
      bestCombination = *combination_it;
    }
  }
  if(combine){
    std::cout << "Best Combination:" << std::endl;
    for (std::list<Flow>::iterator link_it = bestCombination.begin(); link_it != bestCombination.end(); link_it++) {
      std::cout << link_it->originIndex << " -> " << link_it->destIndex << " - " << link_it->interval << std::endl;
    }
  }
  std::cout << "Best Aggregated Throughput:" << bestAggThroughput << std::endl;

  return 0;
}
