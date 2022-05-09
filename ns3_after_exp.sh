RUN=$1
NS3TOPO=topologies/generated_topology_r${RUN}.ns3
AFTERTOPO=topologies/auto_topology_r${RUN}.top

NS3_PATH=/home/juan/ns-3-allinone/ns-3.33
SIM_PATH=/home/juan/juan-windows/after/AFTER_NEW
SCRIPT_PATH=$( cd -- "$( dirname -- "${BASH_SOURCE[0]}" )" &> /dev/null && pwd )

echo $SCRIPT_PATH

mkdir -p proposal-results
mkdir -p topologies

cd $NS3_PATH

echo "Generating random topology using NS3..."
./waf --run "scratch/wireless-unified.cc --distance=50 --autoGenerate=true --staNum=50 --apNum=10 --packetSize=1000 --interval=0.0004 --tracing=false --createTopoFile=${SCRIPT_PATH}/$AFTERTOPO --saveGenerated=${SCRIPT_PATH}/$NS3TOPO --etxOnly --setRun=$RUN" > ${SCRIPT_PATH}/proposal-results/debug_log_ns3_r${RUN}.txt 2>&1

cd $SCRIPT_PATH

echo "Evaluating best solution using GRH algorithms..."
${SIM_PATH}/evaluateSinglePathSetH2 -n 30 -a 0.2 -ls -esf 0.2 -ea -v -p proposal-results/best_solution_r${RUN}. $AFTERTOPO > proposal-results/sim_results_r${RUN}.txt


matchtext=Flows
upper_part=$(sed -e "/$matchtext/,\$d" $NS3TOPO)

#for f in ls -d proposal-results/best_solution_r$RUN.*proposal-results/best_solution_r$RUN.*; do 
for f in $(ls -d proposal-results/best_solution_r${RUN}.g*); do 
#echo $f
extension="${f##*.}"
#echo $extension
lower_part=$(cat ${f})

echo -e "$upper_part\n$lower_part" > proposal-results/topology_best_${extension}_r${RUN}.ns3

cd $NS3_PATH
echo "Evaluating ${extension} best solution using NS3..."
./waf --run "scratch/wireless-unified.cc --flowFile=${SCRIPT_PATH}/proposal-results/topology_best_${extension}_r${RUN}.ns3 --createNodePosFile=${SCRIPT_PATH}/proposal-results/plot_best_${extension}_r${RUN}.plt --tracing=false --flowsOnly=true --setRun=$RUN" > ${SCRIPT_PATH}/proposal-results/ns3_result_${extension}_r${RUN}.txt 2>&1
cd $SCRIPT_PATH
gnuplot ${SCRIPT_PATH}/proposal-results/plot_best_${extension}_r${RUN}.plt
done

cd $NS3_PATH
echo "Evaluating baseline using NS3..."
./waf --run "scratch/wireless-unified.cc --flowFile=${SCRIPT_PATH}/$NS3TOPO --createNodePosFile=${SCRIPT_PATH}/proposal-results/plot_baseline_r${RUN}.plt --tracing=false --flowsOnly=true --setRun=$RUN" > ${SCRIPT_PATH}/proposal-results/ns3_result_base_r${RUN}.txt 2>&1
cd $SCRIPT_PATH
gnuplot ${SCRIPT_PATH}/proposal-results/plot_baseline_r${RUN}.plt