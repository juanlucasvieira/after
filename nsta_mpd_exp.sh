RUN=1
N=5
K=100
alpha=0.2
esf=0.2
topologyGeneration=false
localExec=false
mrl=10000
ci=1

function printUsage()
{
  echo "USAGE: nsta_mpd_exp.sh -r|--run <ns3_run_number> -n <grh_n_value> -a|--alpha <grh_alpha_value> -e|--eliteSetFactor <elite_set_factor> -t|--enableTopoGeneration"
}

while [[ $# -gt 0 ]]
do
key="$1"

case $key in
    -r|--run)
    RUN="$2"
    shift # past argument
    shift # past value
    ;;
    -n)
    N="$2"
    shift # past argument
    shift # past value
    ;;
    -k)
    K="$2"
    shift # past argument
    shift # past value
    ;;
    -a|--alpha)
    alpha="$2"
    shift # past argument
    shift # past value
    ;;
    -e|--eliteSetFactor)
    esf="$2"
    shift # past argument
    shift # past value
    ;;
    -m|--maxRunLimit)
    mrl="$2"
    shift # past argument
    shift # past value
    ;;
    -c|--minConfidenceInterval)
    ci="$2"
    shift # past argument
    shift # past value
    ;;
    -t|--enableTopoGeneration)
    topologyGeneration=true
    shift # past argument
    ;;
    -l|--local)
    localExec=true
    shift # past argument
    ;;
    -h|--help)
    printUsage
    exit
    ;;
    *)    # unknown option
    POSITIONAL+=("$1") # save it in an array for later
	  echo "Unknown option: $1"
    printUsage
    shift # past argument
	exit
    ;;
esac
done

#echo "RUN: ${RUN} N:${N} Alpha: ${alpha} ESF: ${esf}"
#if [ "$topologyGeneration" = true ] ; then
#    echo "TOPO GENERATION ACTIVATED"
#fi

NS3TOPO=topologies/generated_topology_r${RUN}.ns3
AFTERTOPO=topologies/auto_topology_r${RUN}.top

#Server
#NS3_PATH=${HOME}/ns-3-allinone/ns-3.33

NS3_PATH=${HOME}/ns-allinone-3.33/ns-3.33
SIM_PATH=${HOME}/after/AFTER_NEW

# Local
if [ "$localExec" = true ] ; then
    SIM_PATH=${HOME}/juan-windows/after/AFTER_NEW
fi

SCRIPT_PATH=$( cd -- "$( dirname -- "${BASH_SOURCE[0]}" )" &> /dev/null && pwd )

echo $SCRIPT_PATH

mkdir -p proposal-results-N-${N}-a-${alpha}
mkdir -p topologies

cd $NS3_PATH

#if [ "$topologyGeneration" = true ] ; then
    sleep .$[ ( $RANDOM % 99 ) + 1 ]s
    echo "Generating random topology using NS3..."
    ./waf --run "scratch/wireless-unified.cc --distance=100 --autoGenerate=true --staNum=50 --apNum=10 --packetSize=1000 --interval=0.0004 --tracing=false --createTopoFile=${SCRIPT_PATH}/$AFTERTOPO --createNodePosFile=${SCRIPT_PATH}/proposal-results-N-${N}-a-${alpha}/plot_srs_r${RUN}.plt --saveGenerated=${SCRIPT_PATH}/$NS3TOPO --setRun=$RUN" > ${SCRIPT_PATH}/proposal-results-N-${N}-a-${alpha}/ns3_result_base_r${RUN}.txt 2>&1
#fi

cd $SCRIPT_PATH

echo "Evaluating best solution using GRH algorithms..."
${SIM_PATH}/evaluateSinglePathSetH2 -n ${N} -a ${alpha} -ls -ea -v -p proposal-results-N-${N}-a-${alpha}/best_solution_r${RUN}. $AFTERTOPO > proposal-results-N-${N}-a-${alpha}/sim_results_r${RUN}.txt


matchtext=Flows
upper_part=$(sed -e "/$matchtext/,\$d" $NS3TOPO)

#for f in ls -d proposal-results/best_solution_r$RUN.*proposal-results/best_solution_r$RUN.*; do 
for f in $(ls -d proposal-results-N-${N}-a-${alpha}/best_solution_r${RUN}.g*); do 
#echo $f
extension="${f##*.}"
#echo $extension
lower_part=$(cat ${f})

echo -e "$upper_part\n$lower_part" > proposal-results-N-${N}-a-${alpha}/topology_best_${extension}_r${RUN}.ns3

cd $NS3_PATH
echo "Evaluating ${extension} best solution using NS3..."
./waf --run "scratch/wireless-unified.cc --flowFile=${SCRIPT_PATH}/proposal-results-N-${N}-a-${alpha}/topology_best_${extension}_r${RUN}.ns3 --createNodePosFile=${SCRIPT_PATH}/proposal-results-N-${N}-a-${alpha}/plot_best_${extension}_r${RUN}.plt --tracing=false --flowsOnly=true --setRun=$RUN" > ${SCRIPT_PATH}/proposal-results-N-${N}-a-${alpha}/ns3_result_${extension}_r${RUN}.txt 2>&1
cd $SCRIPT_PATH
gnuplot ${SCRIPT_PATH}/proposal-results-N-${N}-a-${alpha}/plot_best_${extension}_r${RUN}.plt
done

cd $NS3_PATH

#fi

#echo "Running NSTA ${K} times..."
#for i in $(seq 1 ${K}); do
i=1
while true; do
    if [ $i -gt $mrl ]; then
        echo "Maximum NSTA run limit achieved"
        break;
    fi

    echo "Running #${i} execution of NSTA..."
    ./waf --run "scratch/nsta-simulation.cc --flowFile=${SCRIPT_PATH}/$NS3TOPO --tracing=false --setRun=$RUN --staOrderSeed=$i" > ${SCRIPT_PATH}/proposal-results-N-${N}-a-${alpha}/nsta_result_r${RUN}_s${i}.txt 2>&1
    
    if [ $i -gt 1 ]; then
        cd $SCRIPT_PATH
        OUTPUT=$(python3 conf-interv-checker.py -d ${SCRIPT_PATH}/proposal-results-N-${N}-a-${alpha}/ -p nsta -c $ci -r $RUN 2>&1)
        echo $OUTPUT 
        grep_output=$(echo $OUTPUT | grep "achieved confidence interval")
        grep_return_code=$? 
        if [ $grep_return_code -eq 0 ]; then
            break
        fi
    fi

    i=$((i+1))
    cd $NS3_PATH
done

sleep .$[ ( $RANDOM % 99 ) + 1 ]s

cd $NS3_PATH

#echo "Running MPD ${K} times..."
#for i in $(seq 1 ${K}); do
i=1
while true; do
    if [ $i -gt $mrl ]; then
        echo "Maximum MPD run limit achieved"
        break;
    fi

    echo "Running #${i} execution of MPD..."
    ./waf --run "scratch/mpd-simulation.cc --flowFile=${SCRIPT_PATH}/$NS3TOPO --tracing=false --setRun=$RUN --staOrderSeed=$i" > ${SCRIPT_PATH}/proposal-results-N-${N}-a-${alpha}/mpd_result_r${RUN}_s${i}.txt 2>&1

    if [ $i -gt 1 ]; then
        cd $SCRIPT_PATH
        OUTPUT=$(python3 conf-interv-checker.py -d ${SCRIPT_PATH}/proposal-results-N-${N}-a-${alpha}/ -p mpd -c $ci -r $RUN 2>&1)
        echo $OUTPUT 
        grep_output=$(echo $OUTPUT | grep "achieved confidence interval")
        grep_return_code=$? 
        if [ $grep_return_code -eq 0 ]; then
            break
        fi
    fi

    i=$((i+1))
    cd $NS3_PATH
done



#cd $NS3_PATH
#echo "Evaluating baseline using NS3..."
#./waf --run "scratch/wireless-unified.cc --flowFile=${SCRIPT_PATH}/$NS3TOPO --createNodePosFile=${SCRIPT_PATH}/proposal-results-N-${N}-a-${alpha}/plot_baseline_r${RUN}.plt --tracing=false --flowsOnly=true --setRun=$RUN" > ${SCRIPT_PATH}/proposal-results-N-${N}-a-${alpha}/ns3_result_base_r${RUN}.txt 2>&1
#cd $SCRIPT_PATH
#gnuplot ${SCRIPT_PATH}/proposal-results-N-${N}-a-${alpha}/plot_baseline_r${RUN}.plt
