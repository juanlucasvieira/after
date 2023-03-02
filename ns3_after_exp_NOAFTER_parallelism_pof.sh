RUN=1
N=5
alpha=0.2
esf=0.2
topologyGeneration=false
localExec=false
jobs=80%
runNS3=true

function printUsage()
{
  echo "USAGE: ns3_after_exp.sh -r|--run <ns3_run_number> -n <grh_n_value> -a|--alpha <grh_alpha_value> -e|--eliteSetFactor <elite_set_factor> -t|--enableTopoGeneration"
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
    -t|--enableTopoGeneration)
    topologyGeneration=true
    shift # past argument
    ;;
    -j)
    jobs="$2"
    shift # past argument
    shift # past value
    ;;
    -l|--local)
    localExec=true
    shift # past argument
    ;;
    --nons3)
    runNS3=false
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
NS3_PATH=${HOME}/ns-3-allinone/ns-3.33
SIM_PATH=${HOME}/after/AFTER_NEW

# Local
if [ "$localExec" = true ] ; then
    SIM_PATH=${HOME}/juan-windows/after/AFTER_NEW
fi

SCRIPT_PATH=$( cd -- "$( dirname -- "${BASH_SOURCE[0]}" )" &> /dev/null && pwd )

echo $SCRIPT_PATH

mkdir -p experiment-parallelism-N-${N}-a-${alpha}-${jobs}\%
mkdir -p topologies



if [ "$topologyGeneration" = true ] ; then
    cd $NS3_PATH
    sleep .$[ ( $RANDOM % 99 ) + 1 ]s
    echo "Generating random topology using NS3..."
    ./waf --run "scratch/wireless-unified.cc --distance=50 --autoGenerate=true --staNum=50 --apNum=10 --packetSize=1000 --interval=0.0004 --tracing=false --createTopoFile=${SCRIPT_PATH}/$AFTERTOPO --saveGenerated=${SCRIPT_PATH}/$NS3TOPO --etxOnly --setRun=$RUN" > ${SCRIPT_PATH}/experiment-parallelism-N-${N}-a-${alpha}-${jobs}\%/debug_log_ns3_r${RUN}.txt 2>&1
fi

cd $SCRIPT_PATH

#echo "Evaluating best solution using GRH algorithms..."
#${SIM_PATH}/evaluateSinglePathSetH2 -n ${N} -a ${alpha} -ls -ea -v -p experiment-parallelism-N-${N}-a-${alpha}-${jobs}\%/best_solution_r${RUN}. $AFTERTOPO > experiment-parallelism-N-${N}-a-${alpha}-${jobs}\%/sim_results_r${RUN}.txt
bash parallelism_proof_of_concept.sh -j ${jobs} -n ${N} -a ${alpha} -r ${RUN}

if [ "$runNS3" = true ] ; then
    matchtext=Flows
    upper_part=$(sed -e "/$matchtext/,\$d" $NS3TOPO)

    #for f in ls -d proposal-results/best_solution_r$RUN.*proposal-results/best_solution_r$RUN.*; do 
    for f in $(ls -d experiment-parallelism-N-${N}-a-${alpha}-${jobs}\%/best_solution_r${RUN}.g*); do 
    #echo $f
    extension="${f##*.}"
    #echo $extension
    lower_part=$(cat ${f})

    echo -e "$upper_part\n$lower_part" > experiment-parallelism-N-${N}-a-${alpha}-${jobs}\%/topology_best_${extension}_r${RUN}.ns3

    cd $NS3_PATH
    echo "Evaluating ${extension} best solution using NS3..."
    ./waf --run "scratch/wireless-unified.cc --flowFile=${SCRIPT_PATH}/experiment-parallelism-N-${N}-a-${alpha}-${jobs}\%/topology_best_${extension}_r${RUN}.ns3 --createNodePosFile=${SCRIPT_PATH}/experiment-parallelism-N-${N}-a-${alpha}-${jobs}\%/plot_best_${extension}_r${RUN}.plt --tracing=false --flowsOnly=true --setRun=$RUN" > ${SCRIPT_PATH}/experiment-parallelism-N-${N}-a-${alpha}-${jobs}\%/ns3_result_${extension}_r${RUN}.txt 2>&1
    cd $SCRIPT_PATH
    gnuplot ${SCRIPT_PATH}/experiment-parallelism-N-${N}-a-${alpha}-${jobs}\%/plot_best_${extension}_r${RUN}.plt
    done

    sleep .$[ ( $RANDOM % 99 ) + 1 ]s
fi

#cd $NS3_PATH
#echo "Evaluating baseline using NS3..."
#./waf --run "scratch/wireless-unified.cc --flowFile=${SCRIPT_PATH}/$NS3TOPO --createNodePosFile=${SCRIPT_PATH}/experiment-parallelism-N-${N}-a-${alpha}-${jobs}\%/plot_baseline_r${RUN}.plt --tracing=false --flowsOnly=true --setRun=$RUN" > ${SCRIPT_PATH}/experiment-parallelism-N-${N}-a-${alpha}-${jobs}\%/ns3_result_base_r${RUN}.txt 2>&1
#cd $SCRIPT_PATH
#gnuplot ${SCRIPT_PATH}/experiment-parallelism-N-${N}-a-${alpha}/plot_baseline_r${RUN}.plt

#mv experiment-parallelism-N-${N}-a-${alpha} experiment-parallelism-N-${N}-a-${alpha}-${jobs}\%
