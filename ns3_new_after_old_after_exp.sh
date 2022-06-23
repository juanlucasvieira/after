RUN=$1
NS3TOPO=topologies/generated_topology_r${RUN}.ns3
AFTERTOPO=topologies/auto_topology_r${RUN}.top
AFTERETXTOPO=topologies/auto_topology_r${RUN}.etx

NS3_PATH=${HOME}/ns-3-allinone/ns-3.33
SIM_PATH=${HOME}/juan-windows/after
SCRIPT_PATH=$( cd -- "$( dirname -- "${BASH_SOURCE[0]}" )" &> /dev/null && pwd )

echo $SCRIPT_PATH

mkdir -p ns3_new_after_old_after_comparison

cd $SCRIPT_PATH

echo "Evaluating R${RUN} using NEW AFTER..."
${SIM_PATH}/AFTER_NEW/evaluateSinglePathSetH2 -ea -fa -bo -v $AFTERTOPO > ns3_new_after_old_after_comparison/new_after_results_r${RUN}.txt

echo "Evaluating R${RUN} using OLD AFTER..."
${SIM_PATH}/AFTER_OLD/evaluateSinglePathSetH2 -bo -v $AFTERETXTOPO > ns3_new_after_old_after_comparison/old_after_results_r${RUN}.txt

cd $NS3_PATH
echo "Evaluating R${RUN} using NS3..."
./waf --run "scratch/wireless-unified.cc --flowFile=${SCRIPT_PATH}/$NS3TOPO --tracing=false --flowsOnly=true --setRun=$RUN" > ${SCRIPT_PATH}/ns3_new_after_old_after_comparison/ns3_result_base_r${RUN}.txt 2>&1
