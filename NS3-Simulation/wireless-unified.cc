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
#include <algorithm>
#include <iostream>
#include "ns3/random-variable-stream.h"
#include "ns3/core-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/network-module.h"
#include "ns3/applications-module.h"
#include "ns3/mobility-module.h"
#include "ns3/csma-module.h"
#include "ns3/internet-module.h"
#include "ns3/yans-wifi-helper.h"
#include "ns3/ssid.h"
#include "ns3/vector.h"
#include "ns3/yans-error-rate-model.h"
#include "ns3/table-based-error-rate-model.h"
#include "ns3/wifi-mac-header.h"
#include "ns3/wifi-net-device.h"
#include "ns3/wifi-phy.h"
#include "ns3/sta-wifi-mac-mpd.h"
#include "ns3/regular-wifi-mac.h"
#include "ns3/traffic-control-helper.h"
#include "ns3/traffic-control-layer.h"
#include "ns3/gnuplot.h"
#include "ns3/propagation-loss-model.h"
#include "ns3/ampdu-subframe-header.h"
#include <chrono>

using namespace ns3;

class Station {
  public:
    int id;
    Mac48Address bssid;
    Ipv4Address ip;
  Station (int sta_id){
      id = sta_id;
  }
};

class AccessPnt {
  public:
    int id, channel;
    Mac48Address bssid;
    Ipv4Address ip;
  AccessPnt (int ap_id, int ap_ch){
      id = ap_id;
      channel = ap_ch;
  }
};

class Flow {
  public:
    int staIndex, apIndex;
    uint32_t flowPacketSize;
    std::string interval;
  Flow (int originNode, int destinationNode, uint32_t pcktSize, std::string packetInterval){
      staIndex = originNode;
      apIndex = destinationNode;
      flowPacketSize = pcktSize;
      interval = packetInterval;
  }
  void SetAP(int newAP)
  {
    apIndex = newAP;
  } 
};

int maxPacketsEtx;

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

    double getSignal(){
      return signalAvg;
    }

    double getETX (){
      return (1.0/std::pow(psrAvg,2));
    }

    double getSamplesBasedETX (){
      double psr = samples / maxPacketsEtx;
      //double psr = (psrAvg * samples) / maxPacketsEtx;
      return (1.0/std::pow(psr,2));
    }

    void print (std::ostream &os) {
      os << source << " -> " << destination << " SignalAvg: " << signalAvg << " NoiseAvg: " << noiseAvg << " SNR: " << getSNR() << " PSR:" << psrAvg << " ETX: " << getETX() << " SAMPLES: " << samples << " ETX (SAMPLE BASED): " << getSamplesBasedETX() << std::endl;
    }
};

NS_LOG_COMPONENT_DEFINE ("ThirdScriptExample"); 

uint32_t packetSize;
//std::string dataTxMode = "HtMcs7";
std::string dataTxMode;
std::string qdataTxMode;

std::map<std::string, LinkStats> linksStats;

WifiTxVector txVectorSample;
bool enable5GHzMode = false;
bool disableMPDU = false;
bool downlink = false;
bool nstaMode = false;
bool mpdMode = false;

std::list<int> valid_channels_list;

std::list<Station> stas_list;
std::list<AccessPnt> aps_list;
std::list<Flow> flows_list;
std::map<int, Vector> node_position_map;
Ipv4InterfaceContainer infraNodesInterfaces;

std::map<int, int> association_map;

int static MAC_LAYER = 1;
int static PHY_LAYER = 2;
int static RECEIVED = 1;
int static FAILURE = 2;
int static RX_MODE = 0;
int static TX_MODE = 1;

class FlowStats {
  public:
    Ipv4Address source;   
    Ipv4Address destination;
    int totalMACTXReceived = 0, totalMACTXDrop = 0, totalPHYTXBegin = 0, totalPHYTXDrop = 0;
    int totalMACRXReceived = 0, totalMACRXDrop = 0, totalPHYRXBegin = 0, totalPHYRXDrop = 0;
    FlowStats (Ipv4Address src, Ipv4Address dst){
      source = src;
      destination = dst;
    }

    void addStatistic(int layer, int code, int mode){
      if (mode == TX_MODE) {
        if (code == RECEIVED && layer == MAC_LAYER) totalMACTXReceived++;
        else if (code == FAILURE && layer == MAC_LAYER) totalMACTXDrop++;
        else if (code == RECEIVED && layer == PHY_LAYER) totalPHYTXBegin++;
        else if (code == FAILURE && layer == PHY_LAYER) totalPHYTXDrop++;
      } else if (mode == RX_MODE) {
        if (code == RECEIVED && layer == MAC_LAYER) totalMACRXReceived++;
        else if (code == FAILURE && layer == MAC_LAYER) totalMACRXDrop++;
        else if (code == RECEIVED && layer == PHY_LAYER) totalPHYRXBegin++;
        else if (code == FAILURE && layer == PHY_LAYER) totalPHYRXDrop++;
      }
      //this->print(std::cout);
    }

    void print (std::ostream &os) {
      os << source << " -> " << destination << " MAC-TX-RCV: " << totalMACTXReceived << " MAC-TX-DRP: " << totalMACTXDrop << " PHY-TX-BGN: " << totalPHYTXBegin << " PHY-TX-DRP: " << totalPHYTXDrop
                                            << " MAC-RX-RCV: " << totalMACRXReceived << " MAC-RX-DRP: " << totalMACRXDrop << " PHY-RX-END: " << totalPHYRXBegin << " PHY-RX-DRP: " << totalPHYRXDrop << std::endl;
    }
};

std::map<std::string, FlowStats> flowStats;

double calculateJainFairness(std::list<double> flow_results){
	double throughputSum = 0;
	double sumOfSquaredThroughputs = 0;
	for (std::list<double>::iterator it = flow_results.begin(); it != flow_results.end(); it++) {
		double x_i = *it;
		throughputSum += x_i;
		sumOfSquaredThroughputs += x_i * x_i;
	}
	return (throughputSum * throughputSum) / (flow_results.size() * sumOfSquaredThroughputs);
}

int getNodeIdFromContext(std::string context){
    std::string nodeIdTxt = context.substr(10,context.length() - 10);
    nodeIdTxt = nodeIdTxt.substr(0,nodeIdTxt.find_first_of("/"));
    return std::stoi(nodeIdTxt);
}

void countPacketTransmissonOrError(std::string context, Ptr<const Packet> packet, int layer, int code, int mode){

  Ptr<Packet> pCopy = packet->Copy();

  //int nodeId = getNodeIdFromContext(context);
  //if (code == FAILURE) {
  //  std::cout << "Node " << nodeId << " Time(ns) " << Simulator::Now().GetNanoSeconds() << " PHY " << (mode == RX_MODE ? "RX " : "TX ") << (code == RECEIVED ? "OK " : "ERROR ") << std::endl;
  //}

  //pCopy->Print(std::cout); //Print packet
  //std::cout << std::endl;

  //bool retry = false;

  if(layer == PHY_LAYER) {
    WifiMacHeader header;
  //pCopy->AddHeader(header);
    pCopy->RemoveHeader(header);
    if(!header.IsData()) return;
    //retry = header.IsRetry();
  }
  
  //pCopy->Print(std::cout); //Print packet
  //std::cout << std::endl;

  
  LlcSnapHeader llcHeader;
  pCopy->RemoveHeader (llcHeader);
  if (llcHeader.GetType () != 0x0800) { //If not a IP packet, return
    return;
  }
  

  //pCopy->Print(std::cout); //Print packet
  //std::cout << std::endl;

  Ipv4Header iph;
  pCopy->RemoveHeader (iph);

  Ipv4Address dest = iph.GetDestination ();
  Ipv4Address source = iph.GetSource ();


  if(mode == RX_MODE){ //Consider reception events only if it is the flow destination
    int nodeId = getNodeIdFromContext(context);

    Ptr<Node> node = NodeList::GetNode(nodeId);
    Ptr<Ipv4> ipv4 = node->GetObject<Ipv4>();
    //std::cout << ipv4->IsDestinationAddress(dest, 0) << std::endl;

    if(!ipv4->IsDestinationAddress(dest, 0)){
      return;
    }
  }

  std::stringstream idstream;
  idstream << source << "-" << dest;
  std::string id = idstream.str();
  //std::cout << "Source: " <<  iph.GetSource () << " Destination: "<< iph.GetDestination () << std::endl;
  if(flowStats.count(id)){
    flowStats.at(id).addStatistic(layer, code, mode);
  } else {
    FlowStats stats (source,dest);
    stats.addStatistic(layer, code, mode);
    flowStats.insert(std::make_pair(id,stats));
  }
}



class NodePhyStats {
  public:
    int nodeId;
    int64_t totalTimeIDLE = 0, totalTimeCCA_BUSY = 0, totalTimeTX = 0, totalTimeRX = 0;
    int64_t totalTimeSWITCHING = 0, totalTimeSLEEP = 0, totalTimeOFF = 0;
    NodePhyStats (int nodeIdentifier){
      nodeId = nodeIdentifier;
    }

    void addStatistic(Time duration, WifiPhyState mode){
      switch (mode){
        case WifiPhyState::IDLE:
          totalTimeIDLE += duration.GetMicroSeconds();
          break;
        case WifiPhyState::CCA_BUSY:
          totalTimeCCA_BUSY += duration.GetMicroSeconds();
          break;
        case WifiPhyState::TX:
          totalTimeTX += duration.GetMicroSeconds();
          break;
        case WifiPhyState::RX:
          totalTimeRX += duration.GetMicroSeconds();
          break;
        case WifiPhyState::SWITCHING:
          totalTimeSWITCHING += duration.GetMicroSeconds();
          break;
        case WifiPhyState::SLEEP:
          totalTimeSLEEP += duration.GetMicroSeconds();
          break;
        case WifiPhyState::OFF:
          totalTimeOFF += duration.GetMicroSeconds();
          break;

      }
    }

    void print (std::ostream &os) {
      double totalTime = totalTimeIDLE + totalTimeCCA_BUSY + totalTimeTX + totalTimeRX + totalTimeSWITCHING + totalTimeSLEEP + totalTimeOFF;
      os << nodeId << " IDLE: " << totalTimeIDLE/totalTime << " CCA_BUSY: " << totalTimeCCA_BUSY/totalTime << " TX: " << totalTimeTX/totalTime << " RX: " << totalTimeRX/totalTime
                                            << " SWITCHING: " << totalTimeSWITCHING/totalTime << " SLEEP: " << totalTimeSLEEP/totalTime << " OFF: " << totalTimeOFF/totalTime << " TOTAL: " << totalTime << std::endl;
    }
};

std::map<int, NodePhyStats> nodeStats;

void PhyStateChange(std::string context, Time start, Time duration, WifiPhyState state){
  int nodeId = getNodeIdFromContext(context);
  if(start.GetSeconds() >= 10) {
    if(nodeStats.count(nodeId)){
      nodeStats.at(nodeId).addStatistic(duration, state);
    } else {
      NodePhyStats stats (nodeId);
      stats.addStatistic(duration, state);
      nodeStats.insert(std::make_pair(nodeId, stats));
    }
  //std::cout << "Node " << nodeId << " PHY_State " << state << " Start(ns) " << start.GetNanoSeconds() << " Duration(ns) " << duration.GetNanoSeconds() << std::endl;
  }
}

//void BackoffCb (std::string context, uint32_t value){
  //int nodeId = getNodeIdFromContext(context);
  //if (nodeId == 20 || nodeId == 16 || nodeId == 30 || nodeId == 55 || nodeId == 7 || nodeId == 50) std::cout << "Node " << nodeId << " Time(ns) " << Simulator::Now().GetNanoSeconds() << " Backoff " << value << " slots" << std::endl;
//}

//void BackoffCWCb (std::string context, uint32_t value1, uint32_t value2){
  //int nodeId = getNodeIdFromContext(context);
  //if (nodeId == 20 || nodeId == 16 || nodeId == 30 || nodeId == 55 || nodeId == 7 || nodeId == 50) std::cout << "Node " << nodeId << " Time(ns) " << Simulator::Now().GetNanoSeconds() << " CW " << value1 << " -> " << value2 << std::endl;
//}

void MacTxDrop (std::string context, Ptr<const Packet> p) {
  countPacketTransmissonOrError(context, p, MAC_LAYER, FAILURE, TX_MODE);
}

void MacTx (std::string context, Ptr<const Packet> p) {
  countPacketTransmissonOrError(context, p, MAC_LAYER, RECEIVED, TX_MODE);
}

void PhyTx (std::string context, Ptr<const Packet> p, double d) {
  //std::cout << "Double: "<< d << std::endl;
  countPacketTransmissonOrError(context, p, PHY_LAYER, RECEIVED, TX_MODE);
}

void PhyTxDrop (std::string context, Ptr<const Packet> p) {
  countPacketTransmissonOrError(context, p, PHY_LAYER, FAILURE, TX_MODE);
}

void PhyRx(std::string context, Ptr<const Packet> p) {
  //Ptr<Packet> pCopy = p->Copy();
  //pCopy->Print(std::cout); //Print packet
  //std::cout << std::endl;

  countPacketTransmissonOrError(context, p, PHY_LAYER, RECEIVED, RX_MODE);
}
void PhyRxDrop(std::string context, Ptr<const Packet> p, WifiPhyRxfailureReason reason) {
  //std::cout << "Reason:" << reason << std::endl;
  countPacketTransmissonOrError(context, p, PHY_LAYER, FAILURE, RX_MODE);
}
void MacRx(std::string context, Ptr<const Packet> p) {
  //Ptr<Packet> pCopy = p->Copy();
  //pCopy->Print(std::cout); //Print packet
  //std::cout << context << std::endl;
  countPacketTransmissonOrError(context, p, MAC_LAYER, RECEIVED, RX_MODE);
}
void MacRxDrop(std::string context, Ptr<const Packet> p) {

  countPacketTransmissonOrError(context, p, MAC_LAYER, FAILURE, RX_MODE);
}

//std::list<ApplicationContainer*> udpClients;

ApplicationContainer* udpClients;

//std::list<Ptr<Application>> m_applications;

std::map<std::string, uint64_t> mpd_rcv_packets_map;
std::map<std::string, uint64_t> mpd_lost_packets_map;

double flow2PhaseDurationSeconds;

bool assoc_disabled = false;

Ptr<WifiMac> getWifiMacOfNode(Ptr<Node> n, int phy_index){
  Ptr<NetDevice> device = n->GetDevice(phy_index);
  Ptr<WifiNetDevice> wifiDevice = DynamicCast<WifiNetDevice> (device);
  Ptr<WifiMac> wifiMac = wifiDevice->GetMac();
  return wifiMac;
}

void MeasureReceivedPacketsAndScheduleStop(){
  assoc_disabled = true;
  std::cout << "MPD second phase start. Measuring received packets so far" << std::endl;
  //for (std::list<AccessPnt>::iterator ap_it = aps_list.begin(); ap_it != aps_list.end(); ap_it++) {
  for (std::list<Flow>::iterator fit = flows_list.begin(); fit != flows_list.end(); fit++){
    if (fit->apIndex < 0){
      continue;
    }
    int flow_dest;
    if (downlink){
      flow_dest = fit->staIndex;
    } else {
      flow_dest = fit->apIndex;
    }
    Ptr<Node> serverNode = NodeList::GetNode(flow_dest);
    for (uint32_t i = 0; i < serverNode->GetNApplications(); i++) {
      Ptr<UdpServer> udpServer = DynamicCast<UdpServer> (serverNode->GetApplication(i));
      if(udpServer){
        UintegerValue portNum;
        udpServer->GetAttribute("Port", portNum);
        std::stringstream idstream;
        idstream << flow_dest << "-" << (int) portNum.Get() - 1;
        std::string server_id = idstream.str();
        //std::cout << portNum.Get() << std::endl;
        uint64_t totalPacketsThrough = udpServer->GetReceived();
        std::cout << "At: "<< Simulator::Now().GetSeconds() << "s - SRC: " << 
                      (int) portNum.Get() - 1 << " DST: " <<  flow_dest << 
                      " - Packets Received So Far: " << (int) totalPacketsThrough << std::endl;
        mpd_rcv_packets_map.insert(std::make_pair(server_id, totalPacketsThrough));
        mpd_lost_packets_map.insert(std::make_pair(server_id, udpServer->GetLost()));
      }
    }
  }
  Simulator::Stop (Seconds (flow2PhaseDurationSeconds));
}

void DisableScanningForAllSTAs(){
  std::cout << "Disabling Scanning for all STAs to start 2nd phase" << std::endl;
  for (std::list<Station>::iterator sta_it = stas_list.begin(); sta_it != stas_list.end(); sta_it++) {
    Ptr<Node> staNode = NodeList::GetNode(sta_it->id);
    Ptr<WifiMac> wifiMac = getWifiMacOfNode(staNode, 0);
    Ptr<StaWifiMacMPD> wifiMacMPD = DynamicCast<StaWifiMacMPD> (wifiMac);
    wifiMacMPD->DisableScanning();
  }
  Simulator::Schedule(Seconds(5), &MeasureReceivedPacketsAndScheduleStop);
}

void AssocCallback(std::string context, Mac48Address bssid){
  // Start sending packets
  int nodeIdSta = getNodeIdFromContext(context);
  Ptr<Node> sta_node = NodeList::GetNode(nodeIdSta);
  
  Ptr<Node> ap_node;
  int ap_ch = -1;

  for (std::list<AccessPnt>::iterator ap_it = aps_list.begin(); ap_it != aps_list.end(); ap_it++) {
    if (bssid == ap_it->bssid) {
      ap_node = NodeList::GetNode(ap_it->id);
      ap_ch = ap_it->channel;
      break;
    }
  }

  if(association_map.count(nodeIdSta) && association_map.at(nodeIdSta) == (int) ap_node->GetId()){
      std::cout << Simulator::Now().GetSeconds() << " STA " << nodeIdSta << " REASSOCIATED to AP " << ap_node->GetId() << " (CH " << ap_ch << ")" << " - " << (int) association_map.size() << " of " << (int) stas_list.size() << std::endl;
  } else {
    if(association_map.count(nodeIdSta) && association_map.at(nodeIdSta) != (int) ap_node->GetId()){
      std::cout << Simulator::Now().GetSeconds() << " STA " << nodeIdSta << " CHANGED ASSOCIATION FROM "<< association_map.at(nodeIdSta)<<" to AP " << ap_node->GetId() << " (CH " << ap_ch << ")" << " - " << (int) association_map.size() << " of " << (int) stas_list.size() << std::endl;
      if (assoc_disabled){
        std::cout << "STA changed association during throughput measurement phase!" << std::endl;
        exit(-1);
      }
      association_map.at(nodeIdSta) = ap_node->GetId();
    } else {
      association_map.insert(std::make_pair(nodeIdSta, ap_node->GetId()));
      //std::cout << "STA " << nodeIdSta << " associated to AP " << ap_node->GetId() << std::endl;
      std::cout << Simulator::Now().GetSeconds() << " STA " << nodeIdSta << " associated to AP " << ap_node->GetId() << " (CH " << ap_ch << ")" << " - " << (int) association_map.size() << " of " << (int) stas_list.size() << std::endl;
    }

    uint32_t flowPacketSize = -1;
    std::string interval;

    for (std::list<Flow>::iterator fit = flows_list.begin(); fit != flows_list.end(); fit++){
      if (fit->staIndex == nodeIdSta){
        flowPacketSize = fit->flowPacketSize;
        interval = fit->interval;
        //std::cout << "Setting flow relationship: " << fit->staIndex << " <-> " << (int) ap_node->GetId() << std::endl;
        fit->SetAP((int) ap_node->GetId());
        //std::cout << "Setting flow relationship: " << fit->staIndex << " <-> " << fit->apIndex << std::endl;
        break;
      }
    }
    //return;

    Ptr<Node> flow_origin_node, flow_dest_node;
    if (downlink){
      flow_origin_node = ap_node;
      flow_dest_node = sta_node;
    } else {
      flow_origin_node = sta_node;
      flow_dest_node = ap_node;
    }

    for (uint32_t j = 0; j < flow_dest_node->GetNApplications() ; j++) {
      Ptr<UdpServer> udpServer = DynamicCast<UdpServer> (flow_dest_node->GetApplication(j));
      if(udpServer){
        UintegerValue portNum;
        udpServer->GetAttribute("Port", portNum);
        if((int) portNum.Get() == ((int) flow_origin_node->GetId()) + 1){
          std::cout << "Flow already set between SRC " << flow_origin_node->GetId() << " and DST " << flow_dest_node->GetId() << ". Skipping flow creation/start..."<< std::endl;
          return;
        }
      }
    }

    UdpServerHelper server (flow_origin_node->GetId() + 1);
    ApplicationContainer serverUDPApp = server.Install(flow_dest_node);

    if (flowPacketSize < 0){
      std::cout << "Flow Packet Size incorrect!" << std::endl;
      exit(1);
    }
    
    Ipv4Address ip_addr = infraNodesInterfaces.GetAddress(flow_dest_node->GetId());
    UdpClientHelper client (ip_addr, flow_origin_node->GetId() + 1);
    client.SetAttribute ("MaxPackets", UintegerValue (4294967295u));
    client.SetAttribute ("Interval", TimeValue (Time (interval))); //packets/s
    client.SetAttribute ("PacketSize", UintegerValue (flowPacketSize)); //bytes
    ApplicationContainer clientUDPApp = client.Install(flow_origin_node);

    if (udpClients != NULL){
      clientUDPApp.Add((*udpClients));
    }
    udpClients = &clientUDPApp;

    float rate = ((flowPacketSize * 8) / std::stod(interval)) / 1000000.0;
    std::cout << "Setting UDP flow: " << flow_origin_node->GetId() << "->" << flow_dest_node->GetId() << " - Rate:" << rate << " Mbps" << std::endl;
  }
}


void PopulateARPcache () {
	Ptr<ArpCache> arp = CreateObject<ArpCache> ();
	arp->SetAliveTimeout (Seconds (3600 * 24 * 365) );

	for (NodeList::Iterator i = NodeList::Begin (); i != NodeList::End (); ++i)
	{
		Ptr<Ipv4L3Protocol> ip = (*i)->GetObject<Ipv4L3Protocol> ();
		NS_ASSERT (ip !=0);
		ObjectVectorValue interfaces;
		ip->GetAttribute ("InterfaceList", interfaces);

		for (ObjectVectorValue::Iterator j = interfaces.Begin (); j != interfaces.End (); j++)
		{
			Ptr<Ipv4Interface> ipIface = (*j).second->GetObject<Ipv4Interface> ();
			NS_ASSERT (ipIface != 0);
			Ptr<NetDevice> device = ipIface->GetDevice ();
			NS_ASSERT (device != 0);
			Mac48Address addr = Mac48Address::ConvertFrom (device->GetAddress () );

			for (uint32_t k = 0; k < ipIface->GetNAddresses (); k++)
			{
				Ipv4Address ipAddr = ipIface->GetAddress (k).GetLocal();
				if (ipAddr == Ipv4Address::GetLoopback ())
					continue;

				ArpCache::Entry *entry = arp->Add (ipAddr);
				Ipv4Header ipv4Hdr;
				ipv4Hdr.SetDestination (ipAddr);
				Ptr<Packet> p = Create<Packet> (100);
				entry->MarkWaitReply (ArpCache::Ipv4PayloadHeaderPair (p, ipv4Hdr));
				entry->MarkAlive (addr);
			}
		}
	}

	for (NodeList::Iterator i = NodeList::Begin (); i != NodeList::End (); ++i)
	{
		Ptr<Ipv4L3Protocol> ip = (*i)->GetObject<Ipv4L3Protocol> ();
		NS_ASSERT (ip !=0);
		ObjectVectorValue interfaces;
		ip->GetAttribute ("InterfaceList", interfaces);

		for (ObjectVectorValue::Iterator j = interfaces.Begin (); j != interfaces.End (); j ++)
		{
			Ptr<Ipv4Interface> ipIface = (*j).second->GetObject<Ipv4Interface> ();
			ipIface->SetAttribute ("ArpCache", PointerValue (arp) );
		}
	}
}

void PrintNodeList () {

  std::cout << "Node List:" << std::endl;
	for (NodeList::Iterator i = NodeList::Begin (); i != NodeList::End (); ++i)
	{
		Ptr<Ipv4L3Protocol> ip = (*i)->GetObject<Ipv4L3Protocol> ();
		NS_ASSERT (ip !=0);
		ObjectVectorValue interfaces;
		ip->GetAttribute ("InterfaceList", interfaces);

		for (ObjectVectorValue::Iterator j = interfaces.Begin (); j != interfaces.End (); j++)
		{
			Ptr<Ipv4Interface> ipIface = (*j).second->GetObject<Ipv4Interface> ();
			Ptr<NetDevice> device = ipIface->GetDevice ();
			Mac48Address addr = Mac48Address::ConvertFrom (device->GetAddress ());

			for (uint32_t k = 0; k < ipIface->GetNAddresses (); k++)
			{
				Ipv4Address ipAddr = ipIface->GetAddress (k).GetLocal();
				if (ipAddr == Ipv4Address::GetLoopback ())
					continue;

        std::cout << "Node " << (*i)->GetId() + 1 << " MAC=" << addr << " IP=" << ipAddr << std::endl;
			}
		}
	}
}


double getPSRFromSignalNoise(WifiTxVector txVector, double signal, double noise){
  double snrLinear = std::pow (10.0, (signal - noise) / 10.0);
  //double psr = yans->GetChunkSuccessRate(WifiMode ("HtMcs7"), txVector, snrLinear, packet->GetSize ()*8);
  double psr = 0;
  if(enable5GHzMode){
    //std::cout << "Using TableBasedErrorModel" << std::endl;
    Ptr <TableBasedErrorRateModel> error_model = CreateObject<TableBasedErrorRateModel> ();
    psr = error_model->GetChunkSuccessRate(txVector.GetMode(), txVector, snrLinear, packetSize * 8);
  } else {
    Ptr <YansErrorRateModel> error_model = CreateObject<YansErrorRateModel> ();
    psr = error_model->GetChunkSuccessRate(txVector.GetMode(), txVector, snrLinear, packetSize * 8);
  } 
  return psr;
}

void MonitorSniffRx (Ptr<const Packet> packet,
                     uint16_t channelFreqMhz,
                     WifiTxVector txVector,
                     MpduInfo aMpdu,
                     SignalNoiseDbm signalNoise,
                     uint16_t staId)

{
  Ptr<Packet> pCopy = packet->Copy();
  //std::cout << "PACKET RECEIVED " << aMpdu.type << std::endl;

  //pCopy->Print(std::cout); //Print packet

  if (aMpdu.type != 0){
    //std::cout << "\nREMOVING AMPDU HEADER" << std::endl;
    AmpduSubframeHeader ampduHeader;
    pCopy->RemoveHeader(ampduHeader);
  }

  WifiMacHeader header;
  pCopy->RemoveHeader(header);
  Mac48Address dest = header.GetAddr1 ();
  Mac48Address source = header.GetAddr2 ();

  if(header.IsRetry()){ //Stop if a retransmissions is received!
    std::cout << "Retransmission!" << std::endl;
    //exit(0);
    return;
  }

  if(header.IsAck()){ //If it is an ACK, return
    //std::cout << "Is ack!" << std::endl;
    return;
  }

  LlcSnapHeader llcHeader;
  pCopy->RemoveHeader (llcHeader);
  if (llcHeader.GetType () != 0x0800) { //If not a IP packet, return
    //std::cout << "\nNot IP!" << std::endl;
    return;
  }

  txVectorSample = WifiTxVector(txVector);

  //std::cout << txVector << "PREAMBLE: " << txVector.GetPreambleType () << " | TX MODE:" << WifiPhy::GetPhyHeaderMode(txVector) << " | PHY+Header Duration:" << WifiPhy::CalculatePhyPreambleAndHeaderDuration(txVector) << " | PHY Preamble Duration:" << WifiPhy::GetPhyPreambleDuration(txVector) << " | PHY HEADER Duration:" << WifiPhy::GetPhyHeaderDuration(txVector) << std::endl;
  
  //std::cout<< "PCKT SIZE " << packet->GetSize() << " TX DURATION " << WifiPhy::CalculateTxDuration(1064, txVector, WIFI_PHY_BAND_2_4GHZ) << std::endl;

  //pCopy->Print(std::cout); //Print packet
  //std::cout << std::endl;

  /*double snrLinear = std::pow (10.0, (signalNoise.signal-signalNoise.noise) / 10.0);
  //double psr = yans->GetChunkSuccessRate(WifiMode ("HtMcs7"), txVector, snrLinear, packet->GetSize ()*8);

  double psr = 0;
  if(enable5GHzMode){
    //std::cout << "Using TableBasedErrorModel" << std::endl;
    Ptr <TableBasedErrorRateModel> error_model = CreateObject<TableBasedErrorRateModel> ();
    psr = error_model->GetChunkSuccessRate(txVector.GetMode(), txVector, snrLinear, packetSize * 8);
  } else {
    Ptr <YansErrorRateModel> error_model = CreateObject<YansErrorRateModel> ();
    psr = error_model->GetChunkSuccessRate(txVector.GetMode(), txVector, snrLinear, packetSize * 8);
  }*/

  double psr = getPSRFromSignalNoise(txVector, signalNoise.signal, signalNoise.noise);

  //double psr = yans->GetChunkSuccessRate(WifiMode (dataTxMode), txVector, snrLinear, packetSize * 8);
  
  if (source != Mac48Address("00:00:00:00:00:00") && dest != Mac48Address("FF:FF:FF:FF:FF:FF") && txVector.GetMode () == WifiMode(qdataTxMode)){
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

void EnablePhyStateTracing () {
  Config::Connect ("/NodeList/*/DeviceList/*/$ns3::WifiNetDevice/Phy/State/State",MakeCallback (&PhyStateChange));
}

void DisablePhyStateTracing () {
  Config::Disconnect ("/NodeList/*/DeviceList/*/$ns3::WifiNetDevice/Phy/State/State",MakeCallback (&PhyStateChange));
}

Ptr<WifiPhy> getWifiPhyOfNode(Ptr<Node> n, int phy_index){
  Ptr<NetDevice> device = n->GetDevice(phy_index);
  Ptr<WifiNetDevice> wifiDevice = DynamicCast<WifiNetDevice> (device);
  Ptr<WifiPhy> wifiPhy = wifiDevice->GetPhy();
  return wifiPhy;
}

int MacToInt(Mac48Address mac){
  int integer = 0;
  std::stringstream mac_ss;
  mac_ss << mac;
  std::stringstream aux_str;
  std::string mac_txt = mac_ss.str();
  mac_txt.erase(std::remove(mac_txt.begin(), mac_txt.end(), ':'), mac_txt.end());
  aux_str << std::hex << mac_txt;
  aux_str >> integer;
  return integer;
}

/*Time GetAckEstimatedTime(WifiTxVector txVector){ //Values according to Tables 10-5 and 10-6 of 802.11-2016.
  WifiMode mode = txVector.GetMode();
  if(mode.GetModulationClass() == WifiModulationClass::WIFI_MOD_CLASS_DSSS){
    if(mode == WifiPhy::GetDsssRate1Mbps())                              return MicroSeconds(304);
    if(txVector.GetPreambleType() == WifiPreamble::WIFI_PREAMBLE_LONG)   return MicroSeconds(248);
    if(txVector.GetPreambleType() == WifiPreamble::WIFI_PREAMBLE_SHORT)  return MicroSeconds(152);
  } else if (mode.GetModulationClass() == WifiModulationClass::WIFI_MOD_CLASS_ERP_OFDM){
    if(mode == WifiPhy::GetErpOfdmRate6Mbps() || mode == WifiPhy::GetErpOfdmRate9Mbps()) { //BSPK
      return MicroSeconds(44);
    } else if(mode == WifiPhy::GetErpOfdmRate12Mbps() || mode == WifiPhy::GetErpOfdmRate18Mbps()) { //QPSK
      return MicroSeconds(32);
    } else { // >=16-QAM
      return MicroSeconds(28);
    }
  } else if (mode.GetModulationClass() == WifiModulationClass::WIFI_MOD_CLASS_OFDM){
    if(mode == WifiPhy::GetOfdmRate6Mbps() || mode == WifiPhy::GetOfdmRate9Mbps()) { //BSPK
      return MicroSeconds(44);
    } else if(mode == WifiPhy::GetOfdmRate12Mbps() || mode == WifiPhy::GetOfdmRate18Mbps()) { //QPSK
      return MicroSeconds(32);
    } else { // >=16-QAM
      return MicroSeconds(28);
    }
  } else if (mode.GetModulationClass() == WifiModulationClass::WIFI_MOD_CLASS_HT){
    if(mode == WifiPhy::GetHtMcs0()){
      return MicroSeconds(44);
    } else if (mode == WifiPhy::GetHtMcs1() || mode == WifiPhy::GetHtMcs2()){
      return MicroSeconds(32);
    } else {
      return MicroSeconds(24);
    }
  }
  std::cerr << "GetAckEstimatedTime() - Modulation not yet implemented! " << mode << " " << mode.GetModulationClass() << std::endl; 
  exit(-1);
}*/

//Values according to Tables 10-5 and 10-6 of 802.11-2016.
Time GetAckEstimatedTime(){
  if (dataTxMode == "HtMcs6"){
    return MicroSeconds(28);
  } else if (dataTxMode == "VhtMcs6"){
    return MicroSeconds(32);
  } else if (dataTxMode == "ErpOfdmRate54Mbps"){
    return MicroSeconds(28);
  } else {
    std::cerr << "GetAckEstimatedTime() - ACK time not yet implemented for mode " << dataTxMode << "! " << std::endl; 
    exit(-1);
  }
}

double GetTxDuration(int payloadSize, NodeContainer node, WifiTxVector txVector, WifiPhyBand band){
  Ptr<WifiPhy> wifiPhy = getWifiPhyOfNode(node.Get(0),0);
  Time SIFS = wifiPhy->GetSifs();
  Time slotTime = wifiPhy->GetSlot();
  Time DIFS = 2 * slotTime + SIFS;
  Time IFS = SIFS + DIFS;
  //Time ackTime = wifiPhy->GetAckTxTime();
  Time ackTime = GetAckEstimatedTime();
  int payloadAndHeaderSize = payloadSize + 60;
  Time packetTxDuration = WifiPhy::CalculateTxDuration(payloadAndHeaderSize, txVector, band);
  
  Time totalTxDuration = packetTxDuration + IFS + ackTime;
  std::cout << "Packet Tx Duration: " << packetTxDuration << " SIFS: " << SIFS << " DIFS: " << DIFS << " ACK TIME: " << ackTime << " TOTAL TX DURATION:" << totalTxDuration.GetSeconds() * 1000000 << std::endl;
  return totalTxDuration.GetSeconds() * 1000000; //Return in Microseconds
}

double GetSimTimeInterval(double totalTxDuration, int payloadSize, double interval, double multiplication_factor){
    double simTimeUnit = totalTxDuration / (1000.0 * multiplication_factor);
    double rate = ((payloadSize * 8) / interval) / 1000000.0;
    double intervalPcktGeneration = (payloadSize * 8) / (rate * 1000000.0);
    double simTimeInterval = (intervalPcktGeneration / simTimeUnit) * 1000.0;
    std::cout << "SimTime Unit: " << simTimeUnit << " RATE: " << rate << " PCKT GENERATION INTERVAL: " << intervalPcktGeneration << " SIM TIME INTERVAL: " << simTimeInterval << std::endl;
    return simTimeInterval;
}

void SaveNodePositionGraph(NodeContainer wifiNodes, std::list<Flow> flows, int run, int distance, std::string filePath){
  // Instantiate the plot and set its title.
  //return path.substr(path.find_last_of("/\\") + 1);
  //Gnuplot plot ("node_position_r"+std::to_string(run)+".png");
  Gnuplot plot (filePath.substr(filePath.find_last_of("\\") + 1, filePath.find_first_of("."))+".png");
  plot.SetTitle ("Node Position");
  plot.SetTerminal ("pngcairo size 1024,768");
  
  // plot.SetLegend ("X Coordinate", "Y Coordinate"); // Set the labels for each axis.

  plot.AppendExtra ("set yrange [0:+" + std::to_string(distance) + "]");
  plot.AppendExtra ("set xrange [0:+" + std::to_string(distance) + "]");

  if(!enable5GHzMode){
    plot.AppendExtra ("set linetype 1 lc 'forest-green'");
    plot.AppendExtra ("set linetype 6 lc 'red'");
    plot.AppendExtra ("set linetype 11 lc 'blue'");
  }
  
  plot.AppendExtra ("plot \"-\" using 1:2:($4) with linespoints notitle lc variable, \"-\" using 1:2:3:($4) with labels point lc variable pt 7 offset char 0,1 notitle");

  std::list<std::string> alist; 
  std::map<int,std::string> nmap; 

  for (std::list<Flow>::iterator fit = flows.begin(); fit != flows.end(); fit++){
    if(fit->apIndex < 0){
      continue;
    }
    Ptr<Node> sta = wifiNodes.Get(fit->staIndex);
    Ptr<MobilityModel> staMobilityModel = sta->GetObject<MobilityModel>();
    Vector staPos = staMobilityModel->GetPosition();
    Ptr<NetDevice> staDevice = sta->GetDevice(0);
    Ptr<WifiNetDevice> staWifiDevice = DynamicCast<WifiNetDevice> (staDevice);
    Ptr<WifiPhy> staWifiPhy = staWifiDevice->GetPhy();
    Ptr<Node> ap = wifiNodes.Get(fit->apIndex);
    Ptr<MobilityModel> apMobilityModel = ap->GetObject<MobilityModel>();
    Vector apPos = apMobilityModel->GetPosition();
    Ptr<NetDevice> apDevice = ap->GetDevice(0);
    Ptr<WifiNetDevice> apWifiDevice = DynamicCast<WifiNetDevice> (apDevice);
    Ptr<WifiPhy> apWifiPhy = apWifiDevice->GetPhy();

    std::string staTxt = std::to_string(staPos.x) + " " + std::to_string(staPos.y) + " " + std::to_string(fit->staIndex) + "_s " + std::to_string(staWifiPhy->GetChannelNumber());
    std::string apTxt = std::to_string(apPos.x) + " " + std::to_string(apPos.y) + " " + std::to_string(fit->apIndex) + "_a " + std::to_string(apWifiPhy->GetChannelNumber());
    
    nmap.insert(std::make_pair(sta->GetId(), staTxt));
    nmap.insert(std::make_pair(ap->GetId(), apTxt));

    //plot.AppendExtra (std::to_string(staPos.x) + " " + std::to_string(staPos.y) + " " + std::to_string(fit->staIndex) + "_s");
    //plot.AppendExtra (std::to_string(apPos.x) + " " + std::to_string(apPos.y) + " " + std::to_string(fit->apIndex) + "_a");
    alist.push_back(staTxt);
    alist.push_back(apTxt);
    //plot.AppendExtra ("");
  }

  std::list<std::string>::iterator nit = alist.begin();
  while(nit != alist.end()){
    plot.AppendExtra (*nit);
    nit++;
    plot.AppendExtra (*nit);
    nit++;
    plot.AppendExtra ("");
  }
  plot.AppendExtra ("e");

  for (std::list<Station>::iterator sta_it = stas_list.begin(); sta_it != stas_list.end(); sta_it++){
    int idx = sta_it->id;
    if(nmap.find(idx) != nmap.end()){
      plot.AppendExtra (nmap.at(idx));
    } else {
      Ptr<Node> node = wifiNodes.Get(idx);
      Ptr<MobilityModel> nodeMobilityModel = node->GetObject<MobilityModel>();
      Vector nodePos = nodeMobilityModel->GetPosition();
      Ptr<NetDevice> nodeDevice = node->GetDevice(0);
      Ptr<WifiNetDevice> nodeWifiDevice = DynamicCast<WifiNetDevice> (nodeDevice);
      Ptr<WifiPhy> nodeWifiPhy = nodeWifiDevice->GetPhy();
      std::string nodeTxt = std::to_string(nodePos.x) + " " + std::to_string(nodePos.y) + " " + std::to_string(node->GetId()) + "_s " + std::to_string(nodeWifiPhy->GetChannelNumber());
      plot.AppendExtra (nodeTxt);
    }
  }

  for (std::list<AccessPnt>::iterator ap_it = aps_list.begin(); ap_it != aps_list.end(); ap_it++) {
    int idx = ap_it->id;
    if(nmap.find(idx) != nmap.end()){
      plot.AppendExtra (nmap.at(idx));
    } else {
      Ptr<Node> node = wifiNodes.Get(idx);
      Ptr<MobilityModel> nodeMobilityModel = node->GetObject<MobilityModel>();
      Vector nodePos = nodeMobilityModel->GetPosition();
      Ptr<NetDevice> nodeDevice = node->GetDevice(0);
      Ptr<WifiNetDevice> nodeWifiDevice = DynamicCast<WifiNetDevice> (nodeDevice);
      Ptr<WifiPhy> nodeWifiPhy = nodeWifiDevice->GetPhy();
      std::string nodeTxt = std::to_string(nodePos.x) + " " + std::to_string(nodePos.y) + " " + std::to_string(node->GetId()) + "_a " + std::to_string(nodeWifiPhy->GetChannelNumber());
      plot.AppendExtra (nodeTxt);
    }
  }


  /*for (uint32_t idx = 0; idx < wifiNodes.GetN(); idx++){
    if(nmap.find(idx) != nmap.end()){
      plot.AppendExtra (nmap.at(idx));
    } else {
      Ptr<Node> node = wifiNodes.Get(idx);
      Ptr<MobilityModel> nodeMobilityModel = node->GetObject<MobilityModel>();
      Vector nodePos = nodeMobilityModel->GetPosition();
      Ptr<NetDevice> nodeDevice = node->GetDevice(0);
      Ptr<WifiNetDevice> nodeWifiDevice = DynamicCast<WifiNetDevice> (nodeDevice);
      Ptr<WifiPhy> nodeWifiPhy = nodeWifiDevice->GetPhy();
      std::string nodeTxt = std::to_string(nodePos.x) + " " + std::to_string(nodePos.y) + " " + std::to_string(node->GetId()) + "_a " + std::to_string(nodeWifiPhy->GetChannelNumber());
      plot.AppendExtra (nodeTxt);
    }
  }*/
  plot.AppendExtra ("e");

  // Open the plot file.
  std::ofstream plotFile (filePath.c_str());

  // Write the plot file.
  plot.GenerateOutput (plotFile);

  // Close the plot file.
  plotFile.close ();
}

std::map<std::string, double> signalMap;

size_t GetPositionHash(){
  std::hash<std::string> hasher;
  std::stringstream string_to_hash;
  for (std::map<int, Vector>::iterator it = node_position_map.begin(); it != node_position_map.end(); it++) {
    int id = it->first;    // key
    Vector pos = it->second;
    string_to_hash << id << " [x=" << pos.x << ", y=" << pos.y << ", z=" << pos.z << "] ";
    std::cout << id << " [x=" << pos.x << ", y=" << pos.y << ", z=" << pos.z << "] " << std::endl;
  }
  size_t hash = hasher(string_to_hash.str());
  std::cout << "Position Hash is:" << hash << std::endl;
  return hash;
}

bool isCacheValid(std::string filePath){
  std::ifstream infile;
  std::stringstream ss_file_name;
  ss_file_name << filePath << ".signal_cache";
  std::string file_path_txt = ss_file_name.str();
  infile.open(file_path_txt);
  std::string line;
  if(!infile){
    std::cout << "Could not open " << file_path_txt << std::endl;
    return false;
  }
  std::getline(infile, line);
  std::stringstream ss;
  ss << GetPositionHash();
  std::string curr_hash = ss.str();
  if(line.compare(curr_hash) == 0){
    std::cout << "Cache is valid " << curr_hash << " - " << line << std::endl;
    infile.close();
    return true;
  }
  std::cout << "Cache is NOT valid " << curr_hash << " - " << line << std::endl;
  infile.close();
  return false;
}

bool ReadSignalInfoCache(std::string filePath){
  std::ifstream infile;
  std::stringstream ss_file_name;
  ss_file_name << filePath << ".signal_cache";
  std::string file_path_txt = ss_file_name.str();
  infile.open(file_path_txt);
  std::string line;
  if(!infile){
    std::cout << "Could not open for reading " << file_path_txt << std::endl;
    return false;
  }
  bool signalInfoAvailable = false;
  std::getline(infile, line); //Skip first line that contains hash
  while (std::getline(infile, line))
  {
    int n1, n2;
    double rssi;
    std::istringstream iss(line);
    if(iss >> n1 >> n2 >> rssi){
      std::stringstream ss1;
      ss1 << n1 << "-" << n2;
      std::string id1 = ss1.str();
      std::stringstream ss2;
      ss2 << n2 << "-" << n1;
      std::string id2 = ss2.str();
      signalMap.insert(std::make_pair(id1, rssi));
      signalMap.insert(std::make_pair(id2, rssi));
      signalInfoAvailable = true;
    }
  }
  infile.close();
  return signalInfoAvailable;
}

void GetAPSignalStatistics(){

  for (std::map<std::string, LinkStats>::iterator it = linksStats.begin(); it != linksStats.end(); it++) {
    
    int n1 = MacToInt(it->second.source) - 1;
    int n2 = MacToInt(it->second.destination) - 1;
    double rssi = it->second.getSignal();

    std::stringstream ss1;
    ss1 << n1 << "-" << n2;
    std::string id1 = ss1.str();

    std::stringstream ss2;
    ss2 << n2 << "-" << n1;
    std::string id2 = ss2.str();

    signalMap.insert(std::make_pair(id1, rssi));
    signalMap.insert(std::make_pair(id2, rssi));

  }
}

std::map<int, int> apNumServingUsers;

void FillAssociationNSTA(){

  for (std::list<AccessPnt>::iterator ap_it = aps_list.begin(); ap_it != aps_list.end(); ap_it++) {
    apNumServingUsers.insert(std::make_pair(ap_it->id, 0));
  }

  std::vector<int> sta_vector;
  Ptr<UniformRandomVariable> randStaChooser = CreateObject<UniformRandomVariable> ();
  for (std::list<Flow>::iterator fit = flows_list.begin(); fit != flows_list.end(); fit++){
    sta_vector.push_back(fit->staIndex);
  }

  while (sta_vector.size() != 0){
    int chosen_index = randStaChooser->GetInteger(0, sta_vector.size() - 1);
    int chosen_sta_id = sta_vector.at(chosen_index);
    sta_vector.erase(sta_vector.begin() + chosen_index);
    //std::cout << "Chosen Index: " << chosen_index << std::endl;

    std::cout << "NSTA - [";
    for (std::map<int, int>::iterator s_it = apNumServingUsers.begin(); s_it != apNumServingUsers.end(); s_it++) {
      std::cout << s_it->first << ": " <<s_it->second << ", ";
    }
    std::cout << "]" << std::endl;

    std::cout << "STA:" << chosen_sta_id << std::endl;
    double best_signal = -100;
    int best_ap = -1;
    int minimumUsersNumber = 10000;
    std::list<int> minimumUsersApList;

    for (std::list<AccessPnt>::iterator ap_it = aps_list.begin(); ap_it != aps_list.end(); ap_it++) {
      std::stringstream ss1;
      ss1 << chosen_sta_id << "-" << ap_it->id;
      std::string id = ss1.str();
      //std::cout << "ID:" << id << std::endl;
      if (signalMap.count(id) == 1 && signalMap.at(id) > -82){ //Empirically, STAs cant associate if signal is below -82, so we set -82 as a threshold
        if (minimumUsersNumber > apNumServingUsers.at(ap_it->id)){
          minimumUsersNumber = apNumServingUsers.at(ap_it->id);
          //std::cout << "NEW MIN IS: " << minimumUsersNumber << std::endl;
          minimumUsersApList.clear();
          minimumUsersApList.push_back(ap_it->id);
          //std::cout << "AP " << ap_it->id << " HAS THE MIN NUMBER OF STAS" << std::endl;
        } else if (minimumUsersNumber == apNumServingUsers.at(ap_it->id)){
          minimumUsersApList.push_back(ap_it->id);
          //std::cout << "AP " << ap_it->id << " HAS THE MIN NUMBER OF STAS" << std::endl;
        }
      } 
    }

    bool random_ap_placeholder = false;
    if (minimumUsersApList.size() == 0){
      random_ap_placeholder = true;
      for (std::list<AccessPnt>::iterator ap_it = aps_list.begin(); ap_it != aps_list.end(); ap_it++) {
        std::stringstream ss1;
        ss1 << chosen_sta_id << "-" << ap_it->id;
        std::string id = ss1.str();
        //std::cout << "ID:" << id << std::endl;
        if (signalMap.count(id) == 1){ //Empirically, STAs cant associate if signal is below -82, so we set -82 as a threshold
          if (minimumUsersNumber > apNumServingUsers.at(ap_it->id)){
            minimumUsersNumber = apNumServingUsers.at(ap_it->id);
            //std::cout << "NEW MIN IS: " << minimumUsersNumber << std::endl;
            minimumUsersApList.clear();
            minimumUsersApList.push_back(ap_it->id);
            //std::cout << "AP " << ap_it->id << " HAS THE MIN NUMBER OF STAS" << std::endl;
          } else if (minimumUsersNumber == apNumServingUsers.at(ap_it->id)){
            minimumUsersApList.push_back(ap_it->id);
            //std::cout << "AP " << ap_it->id << " HAS THE MIN NUMBER OF STAS" << std::endl;
          }
        } 
      }
    }

    std::cout << "AP Signals for STA " << chosen_sta_id << " - [";
    for (std::list<int>::iterator mua_it = minimumUsersApList.begin(); mua_it != minimumUsersApList.end(); mua_it++) {
        std::stringstream ss2;
        ss2 << chosen_sta_id << "-" << *mua_it;
        std::string id = ss2.str();
        double signal = signalMap.at(id);
        std::cout << *mua_it << ": " << signal << ", ";
        if (signal > best_signal){
          best_signal = signal;
          best_ap = *mua_it;
        }
    }
    std::cout << "]" << std::endl;

    if (random_ap_placeholder){
      std::cout << "STA " << chosen_sta_id << " will choose a random placeholder, and it will not count towards the number of the AP's serving STAs." << best_ap << std::endl;
    } else {
      std::cout << "STA " << chosen_sta_id << " will choose " << best_ap << std::endl;

      std::map<int, int>::iterator it = apNumServingUsers.find(best_ap);
      it->second++;    // increment number of users being served by the chosen AP
    }

    for (std::list<Flow>::iterator fit = flows_list.begin(); fit != flows_list.end(); fit++){
      if(fit->staIndex == chosen_sta_id){
        fit->apIndex = best_ap;
      }
    }
  }


}


void WriteSignalInfoCache(std::string filePath){
  std::ofstream file;
  std::stringstream ss_file_name;
  ss_file_name << filePath << ".signal_cache";
  file.open (ss_file_name.str(), std::ios::out | std::ios::trunc);
  if(file.is_open()){
    std::stringstream ss;
    ss << GetPositionHash();
    file << ss.str() << "\n";
    for (std::map<std::string, LinkStats>::iterator it = linksStats.begin(); it != linksStats.end(); it++) {
    //for (std::map<int, Vector>::iterator it = node_position_map.begin(); it != node_position_map.end(); it++) {
      int n1 = MacToInt(it->second.source) - 1;
      int n2 = MacToInt(it->second.destination) - 1;
      double rssi = it->second.getSignal();
      file << n1 << " " << n2 << " " << std::to_string(rssi) << "\n";
    }
  }
  file.close();
}

void GenerateAfterFile(NodeContainer n, std::string filePath){
  std::ofstream file;
  file.open (filePath, std::ios::out | std::ios::trunc);
  if(file.is_open()){
    file << "Links\n";
    for (std::map<std::string, LinkStats>::iterator it = linksStats.begin(); it != linksStats.end(); it++) {
      std::stringstream dst;

      file << MacToInt(it->second.source) - 1 << " " << MacToInt(it->second.destination) - 1 << " " << std::fixed << it->second.getSignal() << "\n";
      file << MacToInt(it->second.destination) - 1 << " " << MacToInt(it->second.source) - 1 << " " << std::fixed << it->second.getSignal() << "\n";

      //file << MacToInt(it->second.source) - 1 << " " << MacToInt(it->second.destination) - 1 << " " << std::fixed << it->second.getSamplesBasedETX() << "\n";
      //file << MacToInt(it->second.destination) - 1 << " " << MacToInt(it->second.source) - 1 << " " << std::fixed << it->second.getSamplesBasedETX() << "\n";

      //file << MacToInt(it->second.source) - 1 << " " << MacToInt(it->second.destination) - 1 << " " << std::fixed << it->second.getETX() << "\n";
      //file << MacToInt(it->second.destination) - 1 << " " << MacToInt(it->second.source) - 1 << " " << std::fixed << it->second.getETX() << "\n";
    }
    file << "Stations\n";
    for (std::list<Station>::iterator sta_it = stas_list.begin(); sta_it != stas_list.end(); sta_it++) {
      file << sta_it->id << " ";
    }
    file << "\n";
    file << "APs\n";
    for (std::list<AccessPnt>::iterator ap_it = aps_list.begin(); ap_it != aps_list.end(); ap_it++) {
      file << ap_it->id << " " << ap_it->channel << "\n";
    }
    //WifiTxVector sampleTxVector;
    //sampleTxVector.SetMode(dataTxMode);
    txVectorSample.SetMode(dataTxMode);
    file << "Flows\n";
    for (std::list<Flow>::iterator fit = flows_list.begin(); fit != flows_list.end(); fit++){
      //double frameTxDuration = GetTxDuration(fit->flowPacketSize, n, txVectorSample, WIFI_PHY_BAND_2_4GHZ);
      double frameTxDuration = 0;
      if(enable5GHzMode){
        frameTxDuration = GetTxDuration(fit->flowPacketSize, n, txVectorSample, WIFI_PHY_BAND_5GHZ);
      } else {
        frameTxDuration = GetTxDuration(fit->flowPacketSize, n, txVectorSample, WIFI_PHY_BAND_2_4GHZ);
      }
      std::cout << "FrameTxDuration" << frameTxDuration << std::endl;
      double simTimeInterval = GetSimTimeInterval(frameTxDuration, fit->flowPacketSize, std::stod(fit->interval), 10000);

      file << fit->staIndex << " " << fit->apIndex << " ? " << (int) simTimeInterval << " " << (int) frameTxDuration << " " << ((fit->flowPacketSize)*8) << "\n";
    }
  }
  file.close();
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
    if (line == "Stations") parser_state = 1;
    else if (line == "APs") parser_state = 2;
    else if (line == "Flows") parser_state = 3;
    else {
      std::istringstream iss(line);
      switch (parser_state){
        case 1: // STA
          int sta_id;
          double sta_x, sta_y, sta_z;
          if ((iss >> sta_id >> sta_x >> sta_y >> sta_z)) {
                if(node_index_map.count(sta_id) > 0){
                  std::cerr << "Node already defined! - Line: " << line << std::endl;
                  exit(-1);
                } else {
                  node_index_map.insert(std::make_pair(sta_id,"sta"));
                  Station sta (sta_id);
                  stas_list.push_back(sta);
                  node_position_map.insert(std::make_pair(sta_id, Vector(sta_x, sta_y, sta_z)));
                  std::cout << "STA - ID: " << sta.id << std::endl;
                }
          } else {
            std::cerr << "Expected STA information! <sta_id> <x_position> <y_position> <z_position> - Line: " << line << std::endl;
            exit(-1);
          }
          break;
        case 2: // AP
          int ap_id, ap_channel;
          double ap_x, ap_y, ap_z;
          if ((iss >> ap_id >> ap_channel >> ap_x >> ap_y >> ap_z)) {
                if(node_index_map.count(ap_id) > 0){
                  std::cerr << "Node already defined! - Line: " << line << std::endl;
                  exit(-1);
                } else {
                  node_index_map.insert(std::make_pair(ap_id,"ap"));
                  AccessPnt ap (ap_id, ap_channel);
                  aps_list.push_back(ap);
                  node_position_map.insert(std::make_pair(ap_id, Vector(ap_x, ap_y, ap_z)));
                  std::cout << "AP - ID: " << ap_id << " Channel: " << ap_channel << std::endl;
                }
          } else {
            std::cerr << "Expected AP information! <ap_id> <ap_channel> <x_position> <y_position> <z_position> - Line: " << line << std::endl;
            exit(-1);
          }
          break;
        case 3: //Flows
          int origin, dest;
          uint32_t pckt_size;
          std::string interval;
          if ((iss >> origin >> dest >> pckt_size >> interval)) { 
                if (origin == dest){
                  std::cerr << "Error: Origin and Destination are the same node" << std::endl;
                  exit(1);
                }
                if (node_index_map.count(origin) == 0){
                  std::cerr << "Error: First node not described in station section - Line: " << line << std::endl;
                  exit(1);
                }
                if (node_index_map.count(dest) == 0){
                  std::cerr << "Error: Second node not described in access point section - Line: " << line << std::endl;
                  exit(1);
                }
                auto it = node_index_map.find(origin);
                if (it->second != "sta"){
                  std::cerr << "Error: First node must be an station!- Line: " << line << std::endl;
                  exit(1);
                }
                it = node_index_map.find(dest);
                if (it->second != "ap"){
                  std::cerr << "Error: Second node must be an access point!- Line: " << line << std::endl;
                  exit(1);
                }
                if(mpdMode){
                  Flow f (origin, -1, pckt_size, interval);
                  flows_list.push_back(f);
                  std::cout << "Flow - STA:" << origin << " AP:" << "?" << " Pct Size:" << pckt_size << " Interval:" << interval << std::endl;
                } else {
                  Flow f (origin, dest, pckt_size, interval);
                  flows_list.push_back(f);
                  std::cout << "Flow - STA:" << origin << " AP:" << dest << " Pct Size:" << pckt_size << " Interval:" << interval << std::endl;
                }
          } else {
            std::cerr << "Expected flow configuration! <sta> <ap> <packet_size> <packet_interval> - Line: " << line << std::endl;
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

void SaveGeneratedTopology(std::list<Station> stas_list, std::list<AccessPnt> aps_list, std::list<Flow> flows_list, std::map<int, Vector> node_position_map, std::string filePath){
  std::ofstream file;
  file.open (filePath, std::ios::out | std::ios::trunc);
  if(file.is_open()){
    file << "Stations\n";
    for (std::list<Station>::iterator sta_it = stas_list.begin(); sta_it != stas_list.end(); sta_it++) {
      Vector sta_pos = node_position_map.at(sta_it->id);
      file << sta_it->id << " " << sta_pos.x << " " << sta_pos.y << " " << sta_pos.z << "\n";
    }
    file << "APs\n";
    for (std::list<AccessPnt>::iterator ap_it = aps_list.begin(); ap_it != aps_list.end(); ap_it++) {
      Vector ap_pos = node_position_map.at(ap_it->id);
      file << ap_it->id << " " << ap_it->channel << " " << ap_pos.x << " " << ap_pos.y << " " << ap_pos.z << "\n";
    }
    file << "Flows\n";
    for (std::list<Flow>::iterator fit = flows_list.begin(); fit != flows_list.end(); fit++){
      //double frameTxDuration = GetTxDuration(fit->flowPacketSize, n, txVectorSample, WIFI_PHY_BAND_2_4GHZ);
      //double simTimeInterval = GetSimTimeInterval(frameTxDuration, fit->flowPacketSize, std::stod(fit->interval), 10000);

      file << fit->staIndex << " " << fit->apIndex << " " << (int) fit->flowPacketSize << " " << fit->interval << "\n";
    }
  }
  file.close();
}

void GenerateStationArrivalSchedule(NodeContainer wifiNodes, Time start_time) {

  //Time start_time = Seconds(5);
  Time interval_between_arrivals = Seconds(2);

  std::vector<int> sta_vector;
  Ptr<UniformRandomVariable> randStaChooser = CreateObject<UniformRandomVariable> ();
  int sta_num = (int) stas_list.size();
  for (int i = 0; i < sta_num; i++)
  {
    sta_vector.push_back(i);
  }

  int counter = 0;
  while (sta_vector.size() != 0){
    int chosen_index = randStaChooser->GetInteger(0, sta_vector.size() - 1);
    //std::cout << "Chosen Index: " << chosen_index << std::endl;
    int chosen_sta_id = sta_vector.at(chosen_index);
    sta_vector.erase(sta_vector.begin() + chosen_index);
    Ptr<WifiPhy> wifiPhy = getWifiPhyOfNode(wifiNodes.Get(chosen_sta_id), 0);
    //wifiPhy->SetOffMode();
    std::cout << "STA " << chosen_sta_id << " will be on at " << (start_time + (interval_between_arrivals * counter)).GetSeconds() << std::endl;
    Simulator::Schedule(start_time + (interval_between_arrivals * counter), &WifiPhy::ResumeFromOff, wifiPhy); 
    counter += 1;
  }
  //Time disabling_time = (start_time + (interval_between_arrivals * counter) + Seconds(20));
  Time disabling_time = (start_time + (interval_between_arrivals * counter)) * 2;
  std::cout << "Scanning will be disabled at " << disabling_time.GetSeconds() << std::endl;
  Simulator::Schedule(disabling_time, &DisableScanningForAllSTAs);
}

void GenerateTopology(int staNum, int apNum, int distance, int packetSizeBytes, std::string flowInterval, std::string generatedTopoFilePath){

  Ptr<UniformRandomVariable> randPosChooser = CreateObject<UniformRandomVariable> ();

  for (int i=0; i < staNum; i++)
  {
    int sta_id = i;
    Station sta (sta_id);
    stas_list.push_back(sta);
    node_position_map.insert(std::make_pair(sta_id, Vector(randPosChooser->GetValue(0,distance), randPosChooser->GetValue(0,distance), 0)));
  }

  Ptr<UniformRandomVariable> randChannelChooser = CreateObject<UniformRandomVariable> ();



  std::cout << " Size: "<< valid_channels_list.size() << std::endl;

  for (int j = staNum; j < staNum + apNum; j++)
  {
    int ap_id = j;
    auto ap_ch_it = valid_channels_list.begin();
    int chosen_ch = randChannelChooser->GetInteger(0, valid_channels_list.size() - 1);
    //std::cout << "Chosen Channel Index: " << chosen_ch << std::endl;
    std::advance(ap_ch_it, chosen_ch);
    int ap_channel = *ap_ch_it;
    AccessPnt ap (ap_id, ap_channel);
    aps_list.push_back(ap);
    node_position_map.insert(std::make_pair(ap_id, Vector(randPosChooser->GetValue(0,distance), randPosChooser->GetValue(0,distance), 0)));
  }

  auto start_time = std::chrono::high_resolution_clock::now();
  for (std::list<Station>::iterator sta_it = stas_list.begin(); sta_it != stas_list.end(); sta_it++) {
      if(mpdMode || nstaMode){
        Flow f (sta_it->id, -1, packetSizeBytes, flowInterval);
        flows_list.push_back(f);
      } else {
        Vector sta_pos = node_position_map.at(sta_it->id);
        
        double min_distance = (Vector(distance,distance,distance) - Vector3D(0,0,0)).GetLength();
        int closer_ap = -1;
        for (std::list<AccessPnt>::iterator ap_it = aps_list.begin(); ap_it != aps_list.end(); ap_it++) {
          Vector ap_pos = node_position_map.at(ap_it->id);
          double sta_ap_distance = (sta_pos - ap_pos).GetLength();
          if(min_distance > sta_ap_distance){
            min_distance = sta_ap_distance;
            closer_ap = ap_it->id;
          }
        }
        Flow f (sta_it->id, closer_ap, packetSizeBytes, flowInterval);
        flows_list.push_back(f);
      }
  }
  auto end_time = std::chrono::high_resolution_clock::now();
  auto time = end_time - start_time;

  std::cout << "SRS decisions took " << time/std::chrono::microseconds(1) << " us to run.\n";

  if(generatedTopoFilePath != ""){
      SaveGeneratedTopology(stas_list, aps_list, flows_list, node_position_map, generatedTopoFilePath);
  }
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

void printNodePositions(NodeContainer wifiNodes){
  // iterate our nodes and print their position.
  for (NodeContainer::Iterator j = wifiNodes.Begin (); j != wifiNodes.End (); ++j) {
       Ptr<Node> object = *j;
       Ptr<MobilityModel> position = object->GetObject<MobilityModel> ();
       NS_ASSERT (position != 0);
       Vector pos = position->GetPosition ();
       std::cout << "Node " << object->GetId () + 1 << ": x=" << pos.x << ", y=" << pos.y << ", z=" << pos.z << std::endl;
  }
}

std::list<std::list<Flow>> buildCombinations(int sta_index, std::list<Flow> assoc_list){
  
  std::list<std::list<Flow>> combinations;
  for (std::list<AccessPnt>::iterator ap_it = aps_list.begin(); ap_it != aps_list.end(); ap_it++) {
    int i = 0;
    for (std::list<Flow>::iterator fit = flows_list.begin(); fit != flows_list.end(); fit++){
      if(i == sta_index){
        //std::cout << fit->staIndex << " -> " << ap_it->id <<  std::endl;
        Flow f (fit->staIndex, ap_it->id, fit->flowPacketSize, fit->interval);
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
      //  std::cout << link_it->staIndex << " -> " << link_it->apIndex << " - " << link_it->interval << std::endl;
      //}
      assoc_list.pop_back();
      combinations.push_back(cmb);
    }
  }
  return combinations;
}

void installGridMobilityModel(NodeContainer wifiNodes, int distance){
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
}

void installSpecificLocation(NodeContainer wifiNodes, std::map<int, Vector> position_map){
  MobilityHelper mobility;
  Ptr<ListPositionAllocator> listPosAll = CreateObject <ListPositionAllocator>();
  for (u_int32_t i = 0; i < wifiNodes.GetN(); i++) {
    listPosAll->Add(position_map.at(i)); // node i
  }
  mobility.SetPositionAllocator(listPosAll);
  mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
  mobility.Install(wifiNodes);
  printNodePositions(wifiNodes);
}

void installRandomBoxLocation(NodeContainer wifiNodes, double maxPosition){
  MobilityHelper mobility;
  std::stringstream ssMaxPos;
  ssMaxPos << "ns3::UniformRandomVariable[Min=0.0|Max=" << maxPosition << "]";
  mobility.SetPositionAllocator("ns3::RandomRectanglePositionAllocator", "X", StringValue(ssMaxPos.str()), "Y", StringValue(ssMaxPos.str()));
  mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
  mobility.Install(wifiNodes);
  printNodePositions(wifiNodes);
}

void getQualityOfLinks(int nodeNumber, double distance, WifiStandard standardMode, std::string qDataTxMode, std::string qControlTxMode, uint32_t qPacketSize, bool tracing, bool verbose, bool randomPos, std::string afterFilePath) {
  
  std::string interval = "0.005";
  //std::string interval = "0.0004";


  NodeContainer wifiNodes;
  wifiNodes.Create(nodeNumber);

  //installGridMobilityModel(wifiNodes, distance);
  if (randomPos){
    installRandomBoxLocation(wifiNodes, distance);
  } else {
    installSpecificLocation(wifiNodes, node_position_map);
  }

  YansWifiChannelHelper channel = YansWifiChannelHelper::Default ();
  YansWifiPhyHelper phy_helper;
  phy_helper.SetChannel (channel.Create ());
  phy_helper.SetPcapDataLinkType (WifiPhyHelper::DLT_IEEE802_11_RADIO);
  if(enable5GHzMode){
    phy_helper.SetErrorRateModel ("ns3::TableBasedErrorRateModel");
  } else {
    phy_helper.SetErrorRateModel ("ns3::YansErrorRateModel");
  }
  phy_helper.SetPreambleDetectionModel ("ns3::ThresholdPreambleDetectionModel",
                                        "MinimumRssi", DoubleValue (-99),
                                        "Threshold", DoubleValue (-6));

  WifiHelper wifi;
  wifi.SetStandard (standardMode);

  //wifi.SetStandard (WIFI_STANDARD_80211n_2_4GHZ);
  // HtMcs7 - DataRate: 65 Mbps
  //std::string controlTxMode = "HtMcs0";
  



  wifi.SetRemoteStationManager ("ns3::ConstantRateWifiManager",
                                 "DataMode", StringValue (qDataTxMode),
                                 "ControlMode", StringValue (qControlTxMode),
                                 "MaxSsrc", UintegerValue(0),  //Disable retransmission
                                 "MaxSlrc", UintegerValue(0)); //Disable retransmission
  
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

  InternetStackHelper stack;
  stack.Install (wifiNodes);

  Ipv4AddressHelper address;
  address.SetBase ("10.1.1.0", "255.255.255.0");
  Ipv4InterfaceContainer nodesInterfaces;
  nodesInterfaces = address.Assign (unifiedNetDevices);

  
  double trafficTime = 5.0;
  double start = 0.0;
  double end = 0.0;

  maxPacketsEtx = (int) ((1/std::stod(interval)) * trafficTime);
  //maxPacketsEtx = 100;
  u_int16_t udpPort = 5000;

  UdpServerHelper server (udpPort-1);
  ApplicationContainer serverApps;
  serverApps.Start (Seconds (0.0));

  std::map<std::string, ApplicationContainer> servers;
  for (uint32_t i=0; i < nodesInterfaces.GetN(); i++){
    for (uint32_t j=i+1; j < nodesInterfaces.GetN(); j++){
        UdpClientHelper client (nodesInterfaces.GetAddress(j), udpPort-1);
        //client.SetAttribute ("MaxPackets", UintegerValue (4294967295u));
        client.SetAttribute ("MaxPackets", UintegerValue (maxPacketsEtx));
        client.SetAttribute ("Interval", TimeValue (Time (interval))); //packets/s
        client.SetAttribute ("PacketSize", UintegerValue (qPacketSize)); //bytes

        end = start + trafficTime;
        ApplicationContainer clientApps = client.Install (wifiNodes.Get(i));
        clientApps.Start (Seconds (start));
        clientApps.Stop (Seconds (end));

        Simulator::Schedule(Seconds(start), &EnableSniffing, j);
        Simulator::Schedule(Seconds(end), &DisableSniffing, j);

        float rate = ((qPacketSize * 8) / std::stod(interval)) / 1000000.0;
        std::cout << "Setting flow " << nodesInterfaces.GetAddress(i) << "->" << nodesInterfaces.GetAddress(j) << " - UDP Rate:" << rate << " Mbps " 
        << "Start: " << start << " End: " << end << " Max Packets:" << maxPacketsEtx << std::endl;
        start = end;
    }
  }

  serverApps.Stop (Seconds (end));
  serverApps.Add(server.Install (wifiNodes));
  
  ShowProgress progress (Seconds (10), std::cerr);
  Simulator::Stop (Seconds (end));

  if (tracing == true) phy_helper.EnablePcapAll ("wifi-etx-phase", true);

  PrintNodeList();
  Simulator::Run();

  
  std::cout << "Topology Link Statistics: " << std::endl;
  for (std::map<std::string, LinkStats>::iterator it = linksStats.begin(); it != linksStats.end(); it++) {
    // it->first    // key
    it->second.print(std::cout);   // value print 
  }

  if(afterFilePath.size() > 0) GenerateAfterFile(wifiNodes, afterFilePath);

  //linksStats.clear();
  Simulator::Destroy ();

}

Mac48Address getNodeMacAddress(Ptr<ns3::Node> n){
  Ptr<NetDevice> device = n->GetDevice(0);
  Ptr<WifiNetDevice> wifiDevice = DynamicCast<WifiNetDevice> (device);
  Ptr<ns3::WifiMac> wifiMac = wifiDevice->GetMac();
  Mac48Address mac = wifiMac->GetAddress();
  return mac;
}

void GenerateAfterFile2(NodeContainer n, std::string filePath, std::map<std::string,double> link_quality_map, std::string file_extension){
  std::ofstream file;

  std::stringstream file_path_name_stream;
  file_path_name_stream << filePath << file_extension;
  std::string filePathName = file_path_name_stream.str();

  file.open (filePathName, std::ios::out | std::ios::trunc);
  if(file.is_open()){
    file << "Links\n";
    for (uint32_t i=0; i < n.GetN(); i++){
      for (uint32_t j=i+1; j < n.GetN(); j++){
        
        std::stringstream idstream;
        idstream << getNodeMacAddress(n.Get(i)) << " -> " << getNodeMacAddress(n.Get(j));
        std::string id = idstream.str();
        //std::cout << id << std::endl;
        file << i << " " << j << " " << std::fixed << link_quality_map.at(id) << "\n";
        file << j << " " << i << " " << std::fixed << link_quality_map.at(id) << "\n";
      }
    }

    file << "Stations\n";
    for (std::list<Station>::iterator sta_it = stas_list.begin(); sta_it != stas_list.end(); sta_it++) {
      file << sta_it->id << " ";
    }
    file << "\n";
    file << "APs\n";
    for (std::list<AccessPnt>::iterator ap_it = aps_list.begin(); ap_it != aps_list.end(); ap_it++) {
      file << ap_it->id << " " << ap_it->channel << "\n";
    }

    txVectorSample.SetMode(dataTxMode);
    file << "Flows\n";
    for (std::list<Flow>::iterator fit = flows_list.begin(); fit != flows_list.end(); fit++){
      double frameTxDuration = 0;
      if(enable5GHzMode){
        frameTxDuration = GetTxDuration(fit->flowPacketSize, n, txVectorSample, WIFI_PHY_BAND_5GHZ);
      } else {
        frameTxDuration = GetTxDuration(fit->flowPacketSize, n, txVectorSample, WIFI_PHY_BAND_2_4GHZ);
      }
      //std::cout << "FrameTxDuration" << frameTxDuration << std::endl;
      double simTimeInterval = GetSimTimeInterval(frameTxDuration, fit->flowPacketSize, std::stod(fit->interval), 10000);
      file << fit->staIndex << " " << fit->apIndex << " ? " << (int) simTimeInterval << " " << (int) frameTxDuration << " " << ((fit->flowPacketSize)*8) << "\n";
    }
  }
  file.close();
  std::cout << "File " << filePathName << " saved" << std::endl;
}

void getQualityOfLinks2(int nodeNumber, double distance, WifiStandard standardMode, std::string qDataTxMode, std::string qControlTxMode, uint32_t qPacketSize, bool tracing, bool verbose, bool randomPos, std::string afterFilePath) {
  NodeContainer wifiNodes;
  wifiNodes.Create(nodeNumber);

  installSpecificLocation(wifiNodes, node_position_map);

  std::map<std::string,double> signal_map; 
  std::map<std::string,double> psr_map;
  std::map<std::string,double> etx_map;

  std::string interval = "0.005";

  YansWifiChannelHelper channel = YansWifiChannelHelper::Default ();
  YansWifiPhyHelper phy_helper;
  phy_helper.SetChannel (channel.Create ());
  phy_helper.SetPcapDataLinkType (WifiPhyHelper::DLT_IEEE802_11_RADIO);
  if(enable5GHzMode){
    phy_helper.SetErrorRateModel ("ns3::TableBasedErrorRateModel");
  } else {
    phy_helper.SetErrorRateModel ("ns3::YansErrorRateModel");
  }
  phy_helper.SetPreambleDetectionModel ("ns3::ThresholdPreambleDetectionModel",
                                        "MinimumRssi", DoubleValue (-99),
                                        "Threshold", DoubleValue (-6));

  WifiHelper wifi;
  wifi.SetStandard (standardMode);

  //wifi.SetStandard (WIFI_STANDARD_80211n_2_4GHZ);
  // HtMcs7 - DataRate: 65 Mbps
  //std::string controlTxMode = "HtMcs0";

  wifi.SetRemoteStationManager ("ns3::ConstantRateWifiManager",
                                 "DataMode", StringValue (qDataTxMode),
                                 "ControlMode", StringValue (qControlTxMode),
                                 "MaxSsrc", UintegerValue(0),  //Disable retransmission
                                 "MaxSlrc", UintegerValue(0)); //Disable retransmission
  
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

  InternetStackHelper stack;
  stack.Install (wifiNodes);

  Ipv4AddressHelper address;
  address.SetBase ("10.1.1.0", "255.255.255.0");
  Ipv4InterfaceContainer nodesInterfaces;
  nodesInterfaces = address.Assign (unifiedNetDevices);

  
  double trafficTime = 5.0;
  double start = 0.0;
  double end = 0.0;

  maxPacketsEtx = (int) ((1/std::stod(interval)) * trafficTime);
  //maxPacketsEtx = 100;
  u_int16_t udpPort = 5000;

  UdpServerHelper server (udpPort-1);
  ApplicationContainer serverApps;
  serverApps.Start (Seconds (0.0));

  int closest_sta_id = -1;
  int closest_ap_id = -1;
  double closest_distance = (Vector(distance,distance,distance) - Vector3D(0,0,0)).GetLength();
  for (std::list<Station>::iterator sta_it = stas_list.begin(); sta_it != stas_list.end(); sta_it++) {
    Vector sta_pos = node_position_map.at(sta_it->id);
    for (std::list<AccessPnt>::iterator ap_it = aps_list.begin(); ap_it != aps_list.end(); ap_it++) {
      Vector ap_pos = node_position_map.at(ap_it->id);
      double sta_ap_distance = (sta_pos - ap_pos).GetLength();
      if(closest_distance > sta_ap_distance){
        closest_distance = sta_ap_distance;
        closest_sta_id = sta_it->id;
        closest_ap_id = ap_it->id;
      }
    }
  }


  std::map<std::string, ApplicationContainer> servers;
  UdpClientHelper client (nodesInterfaces.GetAddress(closest_ap_id), udpPort-1);

  client.SetAttribute ("MaxPackets", UintegerValue (maxPacketsEtx));
  client.SetAttribute ("Interval", TimeValue (Time (interval))); //packets/s
  client.SetAttribute ("PacketSize", UintegerValue (qPacketSize)); //bytes

  end = start + trafficTime;
  ApplicationContainer clientApps = client.Install (wifiNodes.Get(closest_sta_id));
  clientApps.Start (Seconds (start));
  clientApps.Stop (Seconds (end));

  Simulator::Schedule(Seconds(start), &EnableSniffing, closest_ap_id);
  Simulator::Schedule(Seconds(end), &DisableSniffing, closest_ap_id);

  float rate = ((qPacketSize * 8) / std::stod(interval)) / 1000000.0;
  std::cout << "Setting flow " << nodesInterfaces.GetAddress(closest_sta_id) << "->" << nodesInterfaces.GetAddress(closest_ap_id) << " - UDP Rate:" << rate << " Mbps " 
  << "Start: " << start << " End: " << end << " Max Packets:" << maxPacketsEtx << std::endl;
  start = end;

  serverApps.Stop (Seconds (end));
  serverApps.Add(server.Install (wifiNodes));
  
  ShowProgress progress (Seconds (10), std::cerr);
  Simulator::Stop (Seconds (end));

  if (tracing == true){
    phy_helper.EnablePcapAll ("wifi-quality", true);
  }

  PrintNodeList();
  Simulator::Run();

  linksStats.clear();

  Ptr <LogDistancePropagationLossModel> pl_model = CreateObject<LogDistancePropagationLossModel> ();
  for (int i=0; i < nodeNumber; i++){
    Ptr<Node> n1 = wifiNodes.Get(i);
    Ptr<MobilityModel> n1_mob_model = n1->GetObject<MobilityModel>();
    for (int j=i+1; j < nodeNumber; j++){
      Ptr<Node> n2 = wifiNodes.Get(j);
      Ptr<MobilityModel> n2_mob_model = n2->GetObject<MobilityModel>();
      double txPowerDbm = 16.0206; //Based on WifiPhy TxPowerStart parameter
      double signal = pl_model->CalcRxPower (txPowerDbm, n1_mob_model, n2_mob_model);
      //Calculate PSR for MAPE
      double psr = getPSRFromSignalNoise(txVectorSample, signal, -93.966);
      double etx = (1.0/std::pow(psr,2));
      std::stringstream idstream;
      idstream << getNodeMacAddress(n1) << " -> " << getNodeMacAddress(n2);
      std::string id = idstream.str();
      signal_map.insert(std::make_pair(id,signal));
      psr_map.insert(std::make_pair(id, psr));
      etx_map.insert(std::make_pair(id, etx));

      //For compatibility purposes
      std::stringstream idstream2;
      idstream2 << getNodeMacAddress(n1) << "-" << getNodeMacAddress(n2);
      std::string id2 = idstream2.str();
      LinkStats stats (getNodeMacAddress(n1), getNodeMacAddress(n2));
      stats.addSample(signal, -93.966, psr);
      linksStats.insert(std::make_pair(id2,stats));
    }
  }

  
  std::cout << "Topology Link Statistics: " << std::endl;
  for (int i=0; i < nodeNumber; i++){
    for (int j=i+1; j < nodeNumber; j++){
      std::stringstream idstream;
      idstream << getNodeMacAddress(wifiNodes.Get(i)) << " -> " << getNodeMacAddress(wifiNodes.Get(j));
      std::string id = idstream.str();
      //std::cout << i << " -> " << j << " Signal: " << signal_map.at(id) << " PSR: " << psr_map.at(id) << std::endl;
      std::cout << id << " SignalAvg: " << signal_map.at(id)  << " NoiseAvg: " << -93.966 << " SNR: " << -1 << " PSR:" << psr_map.at(id) << " ETX: " << etx_map.at(id)<< " SAMPLES: " << -1 << " ETX (SAMPLE BASED): " << -1 << std::endl;
    }
  }



  if(afterFilePath.size() > 0){
    GenerateAfterFile2(wifiNodes, afterFilePath, signal_map, ".top");
    GenerateAfterFile2(wifiNodes, afterFilePath, etx_map, ".etx");
  }

  //linksStats.clear();
  Simulator::Destroy ();

  
}

std::list<double> simulateTopology(int nodeNumber, double distance, WifiStandard standardMode, std::string controlTxMode, bool tracing, bool verbose, double simulationTime, bool printFlowStatistics, std::string nodePosFilePath, bool downlink, bool enableCtsRts) {

  std::list<double> results;

  NodeContainer wifiNodes;
  wifiNodes.Create(nodeNumber);

  //bool enableCtsRts = false;
  //UintegerValue ctsThr = (enableCtsRts ? UintegerValue (100) : UintegerValue (10000));
  //Config::SetDefault ("ns3::WifiRemoteStationManager::RtsCtsThreshold", ctsThr);

  //installGridMobilityModel(wifiNodes, distance);
  installSpecificLocation(wifiNodes, node_position_map);

  NetDeviceContainer infraUnifiedNetDevices;

  WifiHelper wifiInfra;
  wifiInfra.SetStandard (standardMode);

  if(enableCtsRts){
    wifiInfra.SetRemoteStationManager ("ns3::ConstantRateWifiManager",
                                  "DataMode", StringValue (dataTxMode),
                                  "ControlMode", StringValue (controlTxMode),
                                  "RtsCtsThreshold", UintegerValue (100)
                                  //,"MaxSsrc", UintegerValue(0),  //Disable retransmission
                                  //"MaxSlrc", UintegerValue(0)); //Disable retransmission);)
                                  );
  } else {
    wifiInfra.SetRemoteStationManager ("ns3::ConstantRateWifiManager",
                                  "DataMode", StringValue (dataTxMode),
                                  "ControlMode", StringValue (controlTxMode)
                                  );
  }



  YansWifiChannelHelper ch2 = YansWifiChannelHelper::Default ();
  YansWifiPhyHelper infra_phy;
  infra_phy.SetChannel (ch2.Create ());
  infra_phy.SetPcapDataLinkType (WifiPhyHelper::DLT_IEEE802_11_RADIO);
  if(enable5GHzMode){
    infra_phy.SetErrorRateModel ("ns3::TableBasedErrorRateModel");
  } else {
    infra_phy.SetErrorRateModel ("ns3::YansErrorRateModel");
  }
  
  int delay_to_start_flow_in_s = 10;

  int sta_count = 0;
  // #### STA CONFIG ####
  for (std::list<Flow>::iterator fit = flows_list.begin(); fit != flows_list.end(); fit++){
    WifiMacHelper sta_mac;

    std::string sta_wifi_mac_txt;
    Ssid ssid;
    if (mpdMode) {
      ssid = Ssid (); // Broadcast SSID
      sta_wifi_mac_txt = "ns3::StaWifiMacMPD";
    } else {
      std::string ssidName = "ssid-ap-";
      ssidName.append(std::to_string(fit->apIndex));
      ssid = Ssid (ssidName);
      sta_wifi_mac_txt = "ns3::StaWifiMac";
    }
    sta_mac.SetType (sta_wifi_mac_txt, "Ssid", SsidValue (ssid), "ActiveProbing", BooleanValue (true));
    //sta_mac.SetType ("ns3::AdhocWifiMac");
    infraUnifiedNetDevices.Add(wifiInfra.Install (infra_phy, sta_mac, wifiNodes.Get(fit->staIndex)));

    Ptr<WifiPhy> wifiPhy = getWifiPhyOfNode(wifiNodes.Get(fit->staIndex),0);

    if(mpdMode){
      wifiPhy->SetOperatingChannel(valid_channels_list.front(), 0, 20);
      wifiPhy->SetOffMode();
    } else {
      for (std::list<AccessPnt>::iterator ap_it = aps_list.begin(); ap_it != aps_list.end(); ap_it++) {
        if(ap_it->id == fit->apIndex){
          //wifiPhy->SetChannelNumber(ap_it->channel);
          wifiPhy->SetOperatingChannel(ap_it->channel, 0, 20);
        }
        //wifiPhy->SetCcaEdThreshold(-75);
      }
    }

    if (disableMPDU){
      Ptr<NetDevice> dev = wifiNodes.Get(fit->staIndex)->GetDevice(0);
      Ptr<WifiNetDevice> wifi_dev = DynamicCast<WifiNetDevice>(dev);
      //wifi_dev->GetMac()->SetAttribute("BE_MaxAmpduSize", UintegerValue(180 * (1000 + 104)));
      wifi_dev->GetMac()->SetAttribute("BE_MaxAmpduSize", UintegerValue(0));
    }
 
    if(mpdMode == false){
      wifiPhy->SetOffMode();
      Simulator::Schedule(MilliSeconds(++sta_count), &WifiPhy::ResumeFromOff, wifiPhy);
    }
    if(sta_count > delay_to_start_flow_in_s * 1000){
      sta_count = delay_to_start_flow_in_s * 1000;
    }
    //std::cout << "Configuring STA " << fit->staIndex << "  -  " << wifiNodes.Get(fit->staIndex)->GetId() << std::endl;
  }

  // #### AP CONFIG #### 
  for (std::list<AccessPnt>::iterator ap_it = aps_list.begin(); ap_it != aps_list.end(); ap_it++) {
    WifiMacHelper ap_mac;
    std::string ssidName = "ssid-ap-";
    ssidName.append(std::to_string(ap_it->id));
    Ssid ssid = Ssid (ssidName);
    ap_mac.SetType ("ns3::ApWifiMac","Ssid", SsidValue (ssid), "BeaconGeneration", BooleanValue(true));
    //ap_mac.SetType ("ns3::AdhocWifiMac");
    infraUnifiedNetDevices.Add(wifiInfra.Install (infra_phy, ap_mac, wifiNodes.Get(ap_it->id)));
    //std::cout << "Configuring AP " << ap_it->id << "  -  " << wifiNodes.Get(ap_it->id)->GetId() << std::endl;

    Ptr<NetDevice> device = wifiNodes.Get(ap_it->id)->GetDevice(0);
    Ptr<WifiNetDevice> wifiDevice = DynamicCast<WifiNetDevice> (device);
    Ptr<WifiPhy> wifiPhy = wifiDevice->GetPhy();
    wifiPhy->SetOperatingChannel(ap_it->channel, 0, 20);
    //wifiPhy->SetChannelNumber(ap_it->channel);

    if(mpdMode){
      Ptr<WifiMac> wifiMac = getWifiMacOfNode(wifiNodes.Get(ap_it->id),0);
      ap_it->bssid = wifiMac->GetBssid();
    }

    if (disableMPDU){
      wifiDevice->GetMac()->SetAttribute("BE_MaxAmpduSize", UintegerValue(0));
    }
  }



  InternetStackHelper stack;
  stack.Install (wifiNodes);

  if (mpdMode){
    //GenerateStationArrivalSchedule(wifiNodes, Seconds(delay_to_start_flow_in_s));
    GenerateStationArrivalSchedule(wifiNodes, Seconds(0));
  }

  //int end = 5;



  // Keeps STA/AP WNICs off until the end of Link Statistics collecion.
  /*for (u_int i = 0; i < wifiNodes.GetN() ; i++){
    Ptr<WifiPhy> wifiPhy = getWifiPhyOfNode(wifiNodes.Get(i),0);
    wifiPhy->SetOffMode();
    Simulator::Schedule(Seconds(end), &WifiPhy::ResumeFromOff, wifiPhy); 
  }*/


  for (u_int i=0; i < wifiNodes.GetN(); i++){
    Ptr<Node> node = wifiNodes.Get(i);
    Ptr<Ipv4> ipv4 = node->GetObject<Ipv4> ();
    Ptr<NetDevice> device = node->GetDevice(0);
    infraNodesInterfaces.Add(assignIpAddress("10.1.2.",device,i));
  }

  if(mpdMode){
    for (std::list<AccessPnt>::iterator ap_it = aps_list.begin(); ap_it != aps_list.end(); ap_it++) {
      ap_it->ip = infraNodesInterfaces.GetAddress(ap_it->id);
    }
  }

  Ipv4GlobalRoutingHelper::PopulateRoutingTables ();

  PopulateARPcache(); //Create ARP Cache to avoid sending ARP during simulation.
  
  if(!mpdMode){
    ApplicationContainer serverApps2phase;
    ApplicationContainer clientApps2phase;

    std::cout << "### SECOND PHASE ###" << std::endl;

    for (std::list<Flow>::iterator fit = flows_list.begin(); fit != flows_list.end(); fit++)
    {
      int flow_origin, flow_dest;
      if (downlink){
        flow_origin = fit->apIndex;
        flow_dest = fit->staIndex;
      } else {
        flow_origin = fit->staIndex;
        flow_dest = fit->apIndex;
      }
      UdpServerHelper server2phase (flow_origin+1); //Set port
      serverApps2phase.Add(server2phase.Install (wifiNodes.Get(flow_dest)));
      
      UdpClientHelper client (infraNodesInterfaces.GetAddress(flow_dest), flow_origin+1);
      client.SetAttribute ("MaxPackets", UintegerValue (4294967295u));
      client.SetAttribute ("Interval", TimeValue (Time (fit->interval))); //packets/s
      client.SetAttribute ("PacketSize", UintegerValue (fit->flowPacketSize)); //bytes
      clientApps2phase.Add(client.Install (wifiNodes.Get(flow_origin)));

      float rate = ((fit->flowPacketSize * 8) / std::stod(fit->interval)) / 1000000.0;
      std::cout << "Setting UDP flow: " << infraNodesInterfaces.GetAddress(flow_origin) << "->" << infraNodesInterfaces.GetAddress(flow_dest) << " - Rate:" << rate << " Mbps" << std::endl;
    }

    serverApps2phase.Start (Seconds (delay_to_start_flow_in_s));
    serverApps2phase.Stop (Seconds (delay_to_start_flow_in_s + simulationTime));
    clientApps2phase.Start (Seconds (delay_to_start_flow_in_s));
    clientApps2phase.Stop (Seconds (delay_to_start_flow_in_s + simulationTime));
  }

  //Config::Connect ("/NodeList/*/DeviceList/*/$ns3::WifiNetDevice/Mac/Txop/BackoffTrace", MakeCallback (&BackoffCb));
  //Config::Connect ("/NodeList/*/DeviceList/*/$ns3::WifiNetDevice/Mac/Txop/CwTrace", MakeCallback (&BackoffCWCb));

  if(printFlowStatistics){
    Simulator::Schedule(Seconds (delay_to_start_flow_in_s), &EnablePhyStateTracing);
    Simulator::Schedule(Seconds (delay_to_start_flow_in_s + simulationTime), &DisablePhyStateTracing);

    Config::Connect ("/NodeList/*/DeviceList/*/$ns3::WifiNetDevice/Mac/MacTx",MakeCallback (&MacTx));
    Config::Connect ("/NodeList/*/DeviceList/*/$ns3::WifiNetDevice/Mac/MacTxDrop",MakeCallback (&MacTxDrop));
    Config::Connect ("/NodeList/*/DeviceList/*/$ns3::WifiNetDevice/Phy/PhyTxBegin", MakeCallback (&PhyTx));
    Config::Connect ("/NodeList/*/DeviceList/*/$ns3::WifiNetDevice/Phy/PhyTxDrop", MakeCallback (&PhyTxDrop));

    Config::Connect ("/NodeList/*/DeviceList/*/$ns3::WifiNetDevice/Mac/MacRx",MakeCallback (&MacRx));
    Config::Connect ("/NodeList/*/DeviceList/*/$ns3::WifiNetDevice/Mac/MacRxDrop",MakeCallback (&MacRxDrop));
    Config::Connect ("/NodeList/*/DeviceList/*/$ns3::WifiNetDevice/Phy/PhyRxEnd", MakeCallback (&PhyRx));
    Config::Connect ("/NodeList/*/DeviceList/*/$ns3::WifiNetDevice/Phy/PhyRxDrop", MakeCallback (&PhyRxDrop));
  }

  if(mpdMode){
    // Callback when associated
    Config::Connect ("/NodeList/*/DeviceList/*/$ns3::WifiNetDevice/Mac/$ns3::StaWifiMacMPD/Assoc", MakeCallback (&AssocCallback));
    //Config::Connect ("/NodeList/*/DeviceList/*/$ns3::WifiNetDevice/Mac/$ns3::StaWifiMac/Assoc", MakeCallback (&AssocCallback));
  }

  //Config::Set ("/NodeList/*/DeviceList/*/$ns3::WifiNetDevice/Phy/CcaEdThreshold", DoubleValue(-80));
  ShowProgress progress (Seconds (60), std::cout);
  //ShowProgress progress (Seconds (0.0001), std::cout);
  if (!mpdMode){
    Simulator::Stop (Seconds (delay_to_start_flow_in_s + simulationTime * 10));
  }

  if (tracing == true){
    infra_phy.EnablePcapAll ("wifi", true);
    //infra_phy.EnablePcapAll ("wifi", false);
    //infra_phy.EnablePcap (enableCtsRts ? "rtscts-pcap-node" : "basic-pcap-node" , nodes);
  }

  PrintNodeList();

  Simulator::Run();
  
  std::cout << "Flow Throughput" << std::endl;
  for (std::list<Flow>::iterator fit = flows_list.begin(); fit != flows_list.end(); fit++) {
    int flow_origin, flow_dest;
    if (downlink){
      flow_origin = fit->apIndex;
      flow_dest = fit->staIndex;
    } else {
      flow_origin = fit->staIndex;
      flow_dest = fit->apIndex;
    }
    if (mpdMode && fit->apIndex < 0){
      results.push_back(0);
      std::cout << infraNodesInterfaces.GetAddress(fit->staIndex) << " -> " << "UNASSOCIATED" << " Throughput: " << 0 << " Mbit/s (" << 0  << " Pckts Delivered ("<< 0 << " - " << 0 << ")" << std::endl;  
    } else { 
      Ptr<Node> serverNode = wifiNodes.Get(flow_dest);
      for (uint32_t i = 0; i < serverNode->GetNApplications(); i++) {
        Ptr<UdpServer> udpServer = DynamicCast<UdpServer> (wifiNodes.Get(flow_dest)->GetApplication(i));
        if(udpServer){
          UintegerValue portNum;
          udpServer->GetAttribute("Port", portNum);
          //std::cout << flow_origin << " " << flow_dest << " " << portNum.Get() << std::endl;
          if((int) portNum.Get() == flow_origin + 1){
            //std::cout << portNum.Get() << std::endl;
            uint64_t totalPacketsThrough = udpServer->GetReceived();
            uint64_t totalPacketsLosts = udpServer->GetLost ();
            if (mpdMode){
                std::stringstream idstream;
                idstream << flow_dest << "-" << flow_origin;
                std::string id = idstream.str();
                //std::cout << portNum.Get() << std::endl;
                uint64_t rcv_packets_to_subtract = 0;
                uint64_t lost_packets_to_subtract = 0;
                if(mpd_rcv_packets_map.count(id)){
                  rcv_packets_to_subtract = mpd_rcv_packets_map.at(id);
                }
                if(mpd_lost_packets_map.count(id)){
                  lost_packets_to_subtract = mpd_lost_packets_map.at(id);
                }
                totalPacketsThrough -= rcv_packets_to_subtract;
                //std::cout << "Total: " << udpServer->GetReceived() << " Subtracted: " << rcv_packets_to_subtract << std::endl;
                totalPacketsLosts -= lost_packets_to_subtract;
            }
            double throughput = totalPacketsThrough * fit->flowPacketSize * 8 / (simulationTime * 1000000.0); //Mbit/s
            results.push_back(throughput);
            std::cout << infraNodesInterfaces.GetAddress(flow_origin) << " -> " << infraNodesInterfaces.GetAddress(flow_dest) << ":" << (int)portNum.Get() << " Throughput: " << throughput << " Mbit/s (" << totalPacketsThrough << " Pckts Delivered / " << totalPacketsLosts << " Lost)" << std::endl;
          }
        }
      }
    }
  }

  if(nodePosFilePath != ""){
      SaveNodePositionGraph(wifiNodes, flows_list, SeedManager::GetRun(), distance, nodePosFilePath);
  }

  if(printFlowStatistics){
    for (std::map<std::string, FlowStats>::iterator it = flowStats.begin(); it != flowStats.end(); it++) {
      // it->first    // key
      it->second.print(std::cout);   // value print 
    }
  }

  for (std::map<int, NodePhyStats>::iterator it = nodeStats.begin(); it != nodeStats.end(); it++) {
    // it->first    // key
    it->second.print(std::cout);   // value print 
  }

  return results;
}

int main (int argc, char *argv[])
{
  //Packet::EnablePrinting ();
  //Packet::EnableChecking ();

  //Config::SetDefault("ns3::WifiMacQueue::MaxSize", StringValue("2000p"));
  //Config::SetDefault("ns3::WifiMacQueue::MaxDelay", TimeValue (MilliSeconds (10000)));
  bool verbose = true;
  bool randomPos = false;
  bool tracing = false;
  bool combine = false;
  bool autoGenerate = false;
  bool printFlowStatistics = false;

  bool enableRTSCTS = false;
  bool useN5GHzMode = true;

  
  //bool saveGenerated = false;
  int apNum = 0;
  int staNum = 0;
  //bool createAfterFile = false;
  bool etxOnly = false;
  bool flowsOnly = false;
  packetSize = 1000; // bytes
  //uint32_t port = 9;
  //double numberOfNodes = 3;
  double distance = 100;

  int setRun = -1;
  int staOrderSeed = -1;
  
  double simulationTime = 10;
  std::string filename;
  std::string afterFilePath;
  std::string nodePosFilePath = "";
  std::string generatedTopoFilePath = "";
  WifiStandard standardMode = WIFI_STANDARD_80211g;
  dataTxMode = "ErpOfdmRate54Mbps"; //DataRate: 54 Mbps
  //std::string controlTxMode = "ErpOfdmRate54Mbps";
  std::string controlTxMode = "ErpOfdmRate6Mbps";

  std::string intervalAutoGen = "0.0004";

  CommandLine cmd (__FILE__);
  cmd.AddValue ("verbose", "Tell echo applications to log if true", verbose);
  cmd.AddValue ("random", "Ignore node position in file and use random box allocation", randomPos);
  cmd.AddValue ("tracing", "Enable pcap tracing", tracing);
  cmd.AddValue ("distance", "Distance between nodes / Max node position in random allocation", distance);
  cmd.AddValue ("simulationTime", "Simulation Time in seconds", simulationTime);
  cmd.AddValue ("dataTxMode", "Data TX mode", dataTxMode);  
  cmd.AddValue ("flowFile", "Flow description file name", filename);
  cmd.AddValue ("combine", "Simulate all possible combinations for STAs and APs.", combine);
  cmd.AddValue ("createTopoFile", "Creates AFTER topology file", afterFilePath);
  cmd.AddValue ("createNodePosFile", "Creates Node Position .plt file", nodePosFilePath);
  cmd.AddValue ("etxOnly", "Simulate only the ETX phase, without considering flows", etxOnly);
  cmd.AddValue ("flowsOnly", "Simulate only the Flows phase, ignoring ETX calculation.", flowsOnly);
  cmd.AddValue ("setRun", "Set run number to replicate randomness", setRun);
  cmd.AddValue ("autoGenerate", "Generates a node topology automatically.", autoGenerate);
  cmd.AddValue ("apNum", "Number of APs when generating topology with --autoGenerate option.", apNum);
  cmd.AddValue ("staNum", "Number of STAs when generating topology with --autoGenerate option.", staNum);
  cmd.AddValue ("packetSize", "Flows packet size when generating topology with --autoGenerate option.", packetSize);
  cmd.AddValue ("interval", "Flow interval when generating topology with --autoGenerate option.", intervalAutoGen);
  cmd.AddValue ("saveGenerated", "Save generated topology to file (--autoGenerate enabled).", generatedTopoFilePath);
  cmd.AddValue ("flowStatistics", "Print Flow Statistics in UDP traffic", printFlowStatistics);
  cmd.AddValue ("downlink", "Simulate downlink traffic AP->STA", downlink);
  cmd.AddValue ("enableRTSCTS", "Enables RTS/CTS", enableRTSCTS);
  cmd.AddValue ("enable5GHz", "Enables 5Ghz mode (802.11n, 54Mbps, 20MHz)", enable5GHzMode);
  cmd.AddValue ("useN5GHzMode", "\"n\" enables 802.11n / \"ac\" enables 802.11ac", useN5GHzMode);
  cmd.AddValue ("disableMPDU", "Disables A-MPDU aggregation in 5Ghz mode", disableMPDU);
  cmd.AddValue ("staOrderSeed", "Set STAs arrival order seed in NSTA mode", staOrderSeed);
  cmd.AddValue ("nstaMode", "Set simulation mode as NSTA (STAs associate with APs with less stations.)", nstaMode);
  cmd.AddValue ("mpdMode", "Set simulation mode as MPD (STAs associate with APs with lowest Mean Probe Delay.)", mpdMode);

  cmd.Parse (argc, argv);

  if (setRun > 0){
    SeedManager::SetRun(setRun);
  }

  if(autoGenerate && (staNum == 0 || apNum == 0)){
    std::cout << "Please specify a number of STAs, APs, flow interval and packet size when using autoGenerate option." << std::endl;
    exit(1);
  }

  if(mpdMode && nstaMode){
    std::cout << "Error: MPD and NSTA cannot be used at the same time." << std::endl;
    exit(1);
  }

  if(flowsOnly && nstaMode){
    std::cout << "Error: NSTA mode should not be used with flowsOnly option enabled." << std::endl;
    exit(1);
  }

  if (mpdMode){
    flowsOnly = true;
  }

  if (enable5GHzMode){
    if (useN5GHzMode) {
      standardMode = WIFI_STANDARD_80211n_5GHZ;
      dataTxMode = "HtMcs6"; //DataRate: 58.5 Mbps
      controlTxMode = "HtMcs0"; //DataRate: 24 Mbps
    } else {
      standardMode = WIFI_STANDARD_80211ac;
      dataTxMode = "VhtMcs6"; //.11ac
      controlTxMode = "VhtMcs0"; //.11ac
    }
  }

  if (enable5GHzMode){
    valid_channels_list = {36, 40, 44, 48, 52, 56, 60, 64, 100, 104, 108, 112, 116, 120, 124, 128, 132, 136, 140, 144, 149, 153, 161, 165, 169};
    //valid_channels_list = {32, 36, 40 , 44, 48, 52, 56, 60, 64, 68, 96, 100, 104, 108, 112, 116, 120, 124, 128, 132, 136, 140, 144, 149, 153, 157, 161, 165, 169, 173, 177};
  } else {
    for (int c=1; c <= 11; c += 5){
      std::cout << c << std::endl;
      valid_channels_list.push_back(c);
    }
  }

  // The underlying restriction of 18 is due to the grid position
  // allocator's configuration; the grid layout will exceed the
  // bounding box if more than 18 nodes are provided.
  if (verbose)
    {
      LogComponentEnable ("UdpEchoClientApplication", LOG_LEVEL_INFO);
      LogComponentEnable ("UdpEchoServerApplication", LOG_LEVEL_INFO);
    }

  flow2PhaseDurationSeconds = simulationTime;
  
  int nodeNumber = 0;

  if (autoGenerate){
    GenerateTopology(staNum, apNum, distance, packetSize, intervalAutoGen, generatedTopoFilePath);
    nodeNumber = staNum+apNum;
  } else {
    nodeNumber = ParseTopologyFile(filename);
    if (nstaMode){
      if(isCacheValid(filename) && ReadSignalInfoCache(filename)){
        flowsOnly = true;
      }
    }
  }

  std::list<std::list<Flow>> allCombinations;

  if(!flowsOnly){
    //getQualityOfLinks(nodeNumber, distance, standardMode, controlTxMode, tracing, verbose, randomPos, afterFilePath);
    std::string lowestRateMode = "ErpOfdmRate6Mbps"; //Use lowest mode for RSSI gathering phase

    if (enable5GHzMode){
      //lowestRateMode = "OfdmRate6Mbps";
      if (useN5GHzMode) {
        lowestRateMode = "HtMcs0";
      } else {
        lowestRateMode = "VhtMcs0"; //.11ac
      }
    }

    qdataTxMode = lowestRateMode;
    uint32_t qPcktSize = 20;
    getQualityOfLinks2(nodeNumber, distance, standardMode, lowestRateMode, lowestRateMode, qPcktSize, tracing, verbose, randomPos, afterFilePath);
    //getQualityOfLinks(nodeNumber, distance, standardMode, lowestRateMode, lowestRateMode, qPcktSize, tracing, verbose, randomPos, afterFilePath);
    std::string cachefile;
    if(generatedTopoFilePath != ""){
      cachefile = generatedTopoFilePath;
    } else {
      cachefile = filename;
    }
    if (cachefile != ""){
      WriteSignalInfoCache(cachefile);
    }

    if(nstaMode){
      GetAPSignalStatistics();
    }
  }

  //SeedManager::SetRun (7);

  //GenerateAfterFile();
  if (etxOnly) return 0;

  if (nstaMode || mpdMode){
    if (staOrderSeed == -1){
      auto s_time = std::chrono::high_resolution_clock::now();
      int s = std::chrono::duration_cast<std::chrono::nanoseconds>(s_time.time_since_epoch()).count();
      std::cout << "STA ARRIVAL ORDER SEED: " << s << " (Real - R+S: "<< setRun + s << ")"<< std::endl;
      SeedManager::SetSeed(setRun + s);
    } else {
      std::hash<std::string> hasher;
      std::stringstream string_to_hash;
      string_to_hash << setRun << "" << staOrderSeed;
      size_t hash = hasher(string_to_hash.str());
      std::cout << "STA ARRIVAL ORDER SEED: " << staOrderSeed << " (Real - Hash: "<< hash << ")" << std::endl;
      SeedManager::SetSeed(hash);
    }
  }

  if (nstaMode){
    auto start_time = std::chrono::high_resolution_clock::now();
    FillAssociationNSTA();
    auto end_time = std::chrono::high_resolution_clock::now();
    auto time = end_time - start_time;

    std::cout << "NSTA decisions took " << time/std::chrono::microseconds(1) << " us to run.\n";
    allCombinations.push_back(flows_list);
  } else {
    if (combine){
      std::list<Flow> assoc_list;
      allCombinations = buildCombinations(0, assoc_list);
      for (std::list<std::list<Flow>>::iterator combination_it = allCombinations.begin(); combination_it != allCombinations.end(); combination_it++) {
        std::cout << "Combination:" << std::endl;
        for (std::list<Flow>::iterator link_it = combination_it->begin(); link_it != combination_it->end(); link_it++) {
          std::cout << link_it->staIndex << " -> " << link_it->apIndex << " - " << link_it->interval << std::endl;
        }
      }
    } else {
      allCombinations.push_back(flows_list);
    }
  }

  double bestAggThroughput = 0;
  std::list<Flow> bestCombination;
  for (std::list<std::list<Flow>>::iterator combination_it = allCombinations.begin(); combination_it != allCombinations.end(); combination_it++) {
    double sumOfThroughputs = 0;
    flows_list = *combination_it;
    std::list<double> flow_results = simulateTopology(nodeNumber, distance, standardMode, controlTxMode, tracing, verbose, simulationTime, printFlowStatistics, nodePosFilePath, downlink, enableRTSCTS);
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
    double fairness = calculateJainFairness(flow_results);
    std::cout << "Fairness: " << fairness << std::endl;
  }
  if(combine){
    std::cout << "Best Combination:" << std::endl;
    for (std::list<Flow>::iterator link_it = bestCombination.begin(); link_it != bestCombination.end(); link_it++) {
      std::cout << link_it->staIndex << " -> " << link_it->apIndex << " - " << link_it->interval << std::endl;
    }
  }
  std::cout << "Best Aggregated Throughput:" << bestAggThroughput << std::endl;

  return 0;
}
