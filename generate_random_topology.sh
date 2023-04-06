RUN=$1
NS3TOPO=topologies/generated_topology_r${RUN}.ns3
AFTERTOPO=topologies/auto_topology_r${RUN}.top

NS3_PATH=/home/juanvieira/ns-3-allinone/ns-3.33
SIM_PATH=/home/juanvieira/after/AFTER_NEW
SCRIPT_PATH=$( cd -- "$( dirname -- "${BASH_SOURCE[0]}" )" &> /dev/null && pwd )

echo $SCRIPT_PATH

mkdir -p proposal-results
mkdir -p topologies

cd $NS3_PATH

sleep .$[ ( $RANDOM % 99 ) + 1 ]s

echo "Generating random topology using NS3..."
./waf --run "scratch/wireless-unified.cc --distance=100 --autoGenerate=true --staNum=50 --apNum=10 --packetSize=1000 --interval=0.0004 --tracing=false --createTopoFile=${SCRIPT_PATH}/$AFTERTOPO --saveGenerated=${SCRIPT_PATH}/$NS3TOPO --etxOnly --setRun=$RUN" > ${SCRIPT_PATH}/proposal-results/debug_log_ns3_r${RUN}.txt 2>&1
