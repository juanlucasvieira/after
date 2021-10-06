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

using namespace ns3;

class AccessP {
  public:
    int id, channel;
  AccessP (int id, int channel){
      id = id;
      channel = channel;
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

std::list<int> sta_list;
std::list<AccessP> aps_list;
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

  std::cout << "PREAMBLE: " << txVector.GetPreambleType () << " | TX MODE:" << WifiPhy::GetPhyHeaderMode(txVector) << " | PHY+Header Duration:" << WifiPhy::CalculatePhyPreambleAndHeaderDuration(txVector) << " | PHY Preamble Duration:" << WifiPhy::GetPhyPreambleDuration(txVector) << " | PHY HEADER Duration:" << WifiPhy::GetPhyHeaderDuration(txVector) << std::endl;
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
  stream << "/NodeList/"<< nodeId << "/DeviceList/*/Phy/MonitorSnifferRx";
  Config::ConnectWithoutContext (stream.str(), MakeCallback (&MonitorSniffRx));
}

void DisableSniffing (int nodeId)
{
  std::stringstream stream;
  stream << "/NodeList/"<< nodeId << "/DeviceList/*/Phy/MonitorSnifferRx";
  Config::DisconnectWithoutContext (stream.str(), MakeCallback (&MonitorSniffRx));
}

void ParseTopologyFile (std::string filename){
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
                sta_list.push_front(sta_id);
                std::cout << "STA - ID: " << sta_id << std::endl;
          } else {
            std::cerr << "Expected STA information! <sta_id> - Line: " << line << std::endl;
            exit(-1);
          }
          break;
        case 2: // AP
          int ap_id, ap_channel;
          if ((iss >> ap_id >> ap_channel)) { 
                AccessP ap (ap_id, ap_channel);
                aps_list.push_front(ap);
                std::cout << "AP - ID: " << ap_id << " Channel: " << ap_channel << std::endl;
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
                Flow f (origin, dest, pckt_size, interval);
                flows_list.push_front(f);
                std::cout << "Flow - Origin Node:" << origin << " Destination Node:" << dest << " Pct Size:" << pckt_size << " Interval:" << interval << std::endl;
          } else {
            std::cerr << "Expected flow configuration! <src> <dst> <packet_size> <packet_interval> - Line: " << line << std::endl;
            exit(-1);
          }
          break;
      }
    }
  }
}

int 
main (int argc, char *argv[])
{
  Packet::EnablePrinting ();
  //Packet::EnableChecking ();
  bool verbose = true;
  bool tracing = false;
  packetSize = 1000; // bytes
  //uint32_t port = 9;
  double numberOfNodes = 3;
  double distance = 5;
  std::__cxx11::string interval = "1.000";
  double simulationTime = 10;
  std::string filename;

  CommandLine cmd (__FILE__);
  cmd.AddValue ("verbose", "Tell echo applications to log if true", verbose);
  cmd.AddValue ("tracing", "Enable pcap tracing", tracing);
  cmd.AddValue ("distance", "Distance between nodes", distance);
  cmd.AddValue ("packetSize", "size of application packet sent", packetSize);
  cmd.AddValue ("interval", "interval between packets (s)", interval);
  //cmd.AddValue ("numberOfNodes", "Number of Pairs (STA+AP)", numberOfNodes);  
  cmd.AddValue ("dataTxMode", "Data TX mode", dataTxMode);  
  cmd.AddValue ("flowFile", "Flow description file name", filename);  

  cmd.Parse (argc,argv);

  // The underlying restriction of 18 is due to the grid position
  // allocator's configuration; the grid layout will exceed the
  // bounding box if more than 18 nodes are provided.
  if (verbose)
    {
      LogComponentEnable ("UdpEchoClientApplication", LOG_LEVEL_INFO);
      LogComponentEnable ("UdpEchoServerApplication", LOG_LEVEL_INFO);
    }

  ParseTopologyFile(filename);

  exit(0);

  NodeContainer wifiNodes;
  wifiNodes.Create (numberOfNodes);

  YansWifiChannelHelper channel = YansWifiChannelHelper::Default ();
  YansWifiPhyHelper phy;
  phy.SetChannel (channel.Create ());
  phy.SetPcapDataLinkType (WifiPhyHelper::DLT_IEEE802_11_RADIO);
  phy.SetErrorRateModel ("ns3::YansErrorRateModel");

  Ptr<RateErrorModel> em = 
     CreateObjectWithAttributes<RateErrorModel> ("ErrorRate", DoubleValue(0.49), "ErrorUnit", StringValue ("ERROR_UNIT_PACKET"));

  WifiHelper wifi;
  //wifi.SetRemoteStationManager ("ns3::AarfWifiManager");
  wifi.SetStandard (WIFI_STANDARD_80211g);
  // DataRate: 54 Mbps
  dataTxMode = "ErpOfdmRate54Mbps";
  //std::string controlTxMode = "ErpOfdmRate54Mbps";
  std::string controlTxMode = "ErpOfdmRate6Mbps";


  //wifi.SetStandard (WIFI_STANDARD_80211n_2_4GHZ);
  // HtMcs7 - DataRate: 65 Mbps
  //std::string controlTxMode = "HtMcs0";
  
  wifi.SetRemoteStationManager ("ns3::ConstantRateWifiManager",
                                 "DataMode", StringValue (dataTxMode),
                                 "ControlMode", StringValue (controlTxMode));
  //wifi.SetRemoteStationManager ("ns3::ConstantRateWifiManager",
  //                               "DataMode", StringValue ("DsssRate11Mbps"),
  //                               "ControlMode", StringValue ("DsssRate11Mbps"));

  NetDeviceContainer netDevices;
  WifiMacHelper mac;
  mac.SetType ("ns3::AdhocWifiMac");
  netDevices = wifi.Install (phy, mac, wifiNodes);

  //Config::Set ("/NodeList/*/DeviceList/*/$ns3::WifiNetDevice/Phy/PostReceptionErrorModel", PointerValue (em));

   for (u_int32_t i = 0; i < wifiNodes.GetN(); i++) {
      Ptr<NetDevice> device = wifiNodes.Get(i)->GetDevice(0);
      Ptr<WifiNetDevice> wifiDevice = DynamicCast<WifiNetDevice> (device);
      Ptr<WifiPhy> wifiPhy = wifiDevice->GetPhy();
      Ptr<ns3::WifiMac> wifiMac = wifiDevice->GetMac();
      Ptr<RegularWifiMac> rmac = DynamicCast<RegularWifiMac> (wifiMac);
      wifiPhy->SetSlot(MicroSeconds(9));
   }
  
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


  //Ptr<WifiNetDevice> wifiNetDevice = DynamicCast<WifiNetDevice>(netDevices.Get(0));
  //wifiNetDevice->GetPhy()

  // iterate our nodes and print their position.
  for (NodeContainer::Iterator j = wifiNodes.Begin (); j != wifiNodes.End (); ++j) {
       Ptr<Node> object = *j;
       Ptr<MobilityModel> position = object->GetObject<MobilityModel> ();
       NS_ASSERT (position != 0);
       Vector pos = position->GetPosition ();
       std::cout << "Node " << object->GetId () + 1 << ": x=" << pos.x << ", y=" << pos.y << std::endl;// ", z=" << pos.z << std::endl;
  }

  InternetStackHelper stack;
  stack.Install (wifiNodes);

  Ipv4AddressHelper address;

  address.SetBase ("10.1.1.0", "255.255.255.0");
  Ipv4InterfaceContainer nodesInterfaces;
  nodesInterfaces = address.Assign (netDevices);

  double trafficTime = 5.0;
  double start = 0.0;
  double end = 0.0;
  //double totalTime = ((numberOfNodes - 1) * trafficTime) * numberOfNodes;

  u_int16_t udpPort = 10;

  UdpServerHelper server (udpPort-1);
  ApplicationContainer serverApps;
  serverApps.Start (Seconds (0.0));

  std::map<std::string, ApplicationContainer> servers;
  for (uint32_t i=0; i < nodesInterfaces.GetN(); i++){
    for (uint32_t j=i+1; j < nodesInterfaces.GetN(); j++){
      //if(i != j){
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

        //UdpServerHelper server ((i+1));
        //ApplicationContainer serverApps;
        //serverApps.Start (Seconds (start));
        //serverApps.Stop (Seconds (end));
        //serverApps.Add(server.Install (wifiNodes.Get(j)));

        //std::stringstream ss;
        //ss << nodesInterfaces.GetAddress(i) << "->" << nodesInterfaces.GetAddress(j);
        //std::string key = ss.str();
        //servers.insert(std::make_pair(key,serverApps));

        float rate = ((packetSize * 8) / std::stod(interval)) / 1000000.0;
        std::cout << "Setting flow " << nodesInterfaces.GetAddress(i) << "->" << nodesInterfaces.GetAddress(j) << " - UDP Rate:" << rate << " Mbps " 
        << "Start: " << start << " End: " << end << std::endl;
        //<< " T: " << totalTime << " ServerP: " << j+1 << " Start: " << start << " End:" << end << std::endl;
        start = end;
      //}
    }
  }

  serverApps.Stop (Seconds (end));
  serverApps.Add(server.Install (wifiNodes));

  //Config::ConnectWithoutContext ("/NodeList/*/DeviceList/*/Phy/MonitorSnifferRx", MakeCallback (&MonitorSniffRx));

  Ipv4GlobalRoutingHelper::PopulateRoutingTables ();

  Simulator::Stop (Seconds (end + 1.0));

  if (tracing == true)
    {
      phy.EnablePcapAll ("wifi", false);
    }

  Simulator::Run ();

  std::map<std::string, LinkStats>::iterator it;
  for (it = linksStats.begin(); it != linksStats.end(); it++)
  {
    // it->first    // key
    it->second.print(std::cout);   // value print 
  }

  // #### SECOND PHASE ####
  std::cout << "### SECOND PHASE ###" << std::endl;

  NodeContainer originNodes;
  NodeContainer destinationNodes;
  Ipv4InterfaceContainer originInterfaces;
  Ipv4InterfaceContainer destinationInterfaces;


  UdpServerHelper server2phase (udpPort);
  ApplicationContainer serverApps2phase;
  ApplicationContainer clientApps2phase;

  if(flows_list.size() > 0){
    for (std::list<Flow>::iterator fit = flows_list.begin(); fit != flows_list.end(); fit++)
    {
      serverApps2phase.Add(server2phase.Install (wifiNodes.Get(fit->destIndex)));
      
      UdpClientHelper client (nodesInterfaces.GetAddress(fit->destIndex), udpPort);
      client.SetAttribute ("MaxPackets", UintegerValue (4294967295u));
      client.SetAttribute ("Interval", TimeValue (Time (fit->interval))); //packets/s
      client.SetAttribute ("PacketSize", UintegerValue (fit->packetSize)); //bytes
      //std::cout <<  << std::endl;
      clientApps2phase.Add(client.Install (wifiNodes.Get(fit->originIndex)));

      float rate = ((fit->packetSize * 8) / std::stod(fit->interval)) / 1000000.0;
      std::cout << "Setting UDP flow: " << nodesInterfaces.GetAddress(fit->originIndex) << "->" << nodesInterfaces.GetAddress(fit->destIndex) << " - Rate:" << rate << " Mbps" << std::endl;
    }

    serverApps2phase.Start (Seconds (5));
    serverApps2phase.Stop (Seconds (5 + simulationTime));
    clientApps2phase.Start (Seconds (5));
    clientApps2phase.Stop (Seconds (5 + simulationTime));
  } else {
    for (uint32_t i=0; i < numberOfNodes; i++){
      if( i < numberOfNodes/2 ){
        originNodes.Add(wifiNodes.Get(i));
        originInterfaces.Add(nodesInterfaces.Get(i));
        //std::cout << i << std::endl;
      } else {
        destinationNodes.Add(wifiNodes.Get(i));
        destinationInterfaces.Add(nodesInterfaces.Get(i));
      }
    }

    UdpServerHelper server2phase (udpPort);
    ApplicationContainer serverApps2phase = server2phase.Install (destinationNodes);
    serverApps2phase.Start (Seconds (5.0));
    serverApps2phase.Stop (Seconds (5.0 + simulationTime));

    for (uint32_t i=0; i < destinationInterfaces.GetN(); i++){
      UdpClientHelper client (destinationInterfaces.GetAddress(i), udpPort);
      client.SetAttribute ("MaxPackets", UintegerValue (4294967295u));
      client.SetAttribute ("Interval", TimeValue (Time (interval))); //packets/s
      client.SetAttribute ("PacketSize", UintegerValue (packetSize)); //bytes

      ApplicationContainer clientApps = client.Install (originNodes.Get(i));
      clientApps.Start (Seconds (5.0));
      clientApps.Stop (Seconds (5.0 + simulationTime));

      float rate = ((packetSize * 8) / std::stod(interval)) / 1000000.0;
      std::cout << "Setting flow of node " << i << " " << originInterfaces.GetAddress(i) << "->" << destinationInterfaces.GetAddress(i) << " - UDP Rate:" << rate << " Mbps" << std::endl;
    }
  }

  Simulator::Stop (Seconds (end + 100 + simulationTime));

  Simulator::Run();
  
    for (std::list<Flow>::iterator fit = flows_list.begin(); fit != flows_list.end(); fit++) {
      //serverApps2phase.GEt
      Ptr<Node> serverNode = wifiNodes.Get(fit->destIndex);
      for (uint32_t i = 0; i < serverNode->GetNApplications() ; i++) {
        Ptr<UdpServer> udpServer = DynamicCast<UdpServer> (wifiNodes.Get(fit->destIndex)->GetApplication(i));
        if(udpServer){
          UintegerValue portNum;
          udpServer->GetAttribute("Port", portNum);
          if(portNum.Get() == udpPort){
            //std::cout << portNum.Get() << std::endl;
            uint64_t totalPacketsThrough = udpServer->GetReceived();
            uint32_t totalPacketsLosts = udpServer->GetLost ();
            double throughput = totalPacketsThrough * fit->packetSize * 8 / (simulationTime * 1000000.0); //Mbit/s
            std::cout << nodesInterfaces.GetAddress(fit->originIndex) << " -> " << nodesInterfaces.GetAddress(fit->destIndex) << " Throughput: " << throughput << " Mbit/s (" << totalPacketsThrough << " Pckts Delivered / " << totalPacketsLosts << " Lost)" << std::endl;
          }
        }
      }
      //Ptr<UdpServer> udpServer = wifiNodes.Get(fit->destIndex)->GetObject (TypeId ("ns3::UdpServer"));
      //udpServer->GetReceived();
      //uint64_t totalPacketsThrough = wifiNodes.Get(fit->destIndex)->GetObject<UdpServer> ()->GetReceived();
      //uint32_t totalPacketsLosts = wifiNodes.Get(fit->destIndex)->GetObject<UdpServer> ()->GetLost ();
      // double throughput = totalPacketsThrough * packetSize * 8 / (simulationTime * 1000000.0); //Mbit/s
       // std::cout << "Throughput: " << throughput << " Mbit/s (" << totalPacketsThrough << " Pckts Delivered / " << totalPacketsLosts << " Lost)" << std::endl;
    }

  //for (uint32_t i = 0; i < serverApps2phase.GetN() ; i++) {
    //Get and print results

  //  uint64_t totalPacketsThrough = DynamicCast<UdpServer> (serverApps2phase.Get (i))->GetReceived ();
  //  uint32_t totalPacketsLosts = DynamicCast<UdpServer> (serverApps2phase.Get (i))->GetLost ();
  //  double throughput = totalPacketsThrough * packetSize * 8 / (simulationTime * 1000000.0); //Mbit/s
  //  std::cout << "Throughput: " << throughput << " Mbit/s (" << totalPacketsThrough << " Pckts Delivered / " << totalPacketsLosts << " Lost)" << std::endl;
  //}

  Simulator::Destroy ();

  return 0;
}
