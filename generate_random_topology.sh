RUN=$1
STA=$2
AP=$3
NS3TOPO=topologies_${STA}_STA_${AP}_AP/generated_topology_r${RUN}.ns3
AFTERTOPO=topologies_${STA}_STA_${AP}_AP/auto_topology_r${RUN}

NS3TOPO5=topologies_${STA}_STA_${AP}_AP/generated_5ghz_topology_r${RUN}.ns3
AFTERTOPO5=topologies_${STA}_STA_${AP}_AP/auto_5ghz_topology_r${RUN}

NS3_PATH=/home/juanvieira/ns-allinone-3.35/ns-3.35
SIM_PATH=/home/juanvieira/after

SCRIPT_PATH=$( cd -- "$( dirname -- "${BASH_SOURCE[0]}" )" &> /dev/null && pwd )

echo $SCRIPT_PATH

#mkdir -p proposal-results
mkdir -p topologies_${STA}_STA_${AP}_AP/

cd $NS3_PATH

sleep .$[ ( $RANDOM % 99 ) + 1 ]s

echo "Generating random topology using NS3..."
./waf --run "scratch/wireless-unified.cc --distance=100 --autoGenerate=true --staNum=${STA} --apNum=${AP} --packetSize=1000 --interval=0.0004 --tracing=false --createTopoFile=${SCRIPT_PATH}/$AFTERTOPO --saveGenerated=${SCRIPT_PATH}/$NS3TOPO --etxOnly --setRun=$RUN" > ${SCRIPT_PATH}/topologies_${STA}_STA_${AP}_AP/debug_log_ns3_r${RUN}.txt 2>&1

#./waf --run "scratch/wireless-unified.cc --distance=100 --autoGenerate=true --staNum=${STA} --apNum=${AP} --packetSize=1000 --enable5GHz=true --interval=0.0004 --tracing=false --createTopoFile=${SCRIPT_PATH}/$AFTERTOPO5 --saveGenerated=${SCRIPT_PATH}/$NS3TOPO5 --etxOnly --setRun=$RUN" > ${SCRIPT_PATH}/topologies_${STA}_STA_${AP}_AP/debug_log_ns3_r${RUN}.txt 2>&1

#cd $SCRIPT_PATH
#python3 ${SIM_PATH}/put_etx_on_topology.py -d1 topologies_${STA}_STA_${AP}_AP/ -d2 topologies_${STA}_STA_${AP}_AP/ -r ${RUN}
