RUN=1
N=5
alpha=0.2
esf=0
STA=10
topologyGeneration=false
localExec=false
enable5GHz=false
enable5GHz_txt="false"
mrl=10
ci=1
downlink=""
downlink_txt="false"
flow_mode="uplink"
skipNSTA=false
skipHeuristics=false
skipSRS=false
skipMPD=false
noampdu="-na"

function printUsage()
{
  echo "USAGE: experiment_heuristics.sh -n <heuristic_N_param> -a <heuristic_alpha_param> -r|--run <run_number> -s|--staNum <sta_number>"
  echo "Optional:"
  echo "-esf Set Elite Set Factor (between 0 and 1)"
  echo "-d Enables downlink"
  echo "--5GHz Enables 5GHz simulation"
  echo "--skipHeuristics Skip GRH heuristics"
  echo "--skipNSTA Skip NSTA"
  echo "--skipMPD Skip MPD"
  echo "--skipSRS Skip baseline simulation using NS3"
  #echo "-na|--noampdu Disables A-MPDU in PBE and NS3"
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
    -s)
    STA="$2"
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
    --5GHz)
    enable5GHz=true
    enable5GHz_txt="true"
    noampdu=""
    shift # past argument
    ;;
    -l|--local)
    localExec=true
    shift # past argument
    ;;
    -d|--downlink)
    downlink_txt="true"
    downlink="-d"
    flow_mode="downlink"
    shift
    ;;
    --skipHeuristics)
    skipHeuristics=true
    shift # past argument
    ;;
    --skipMPD)
    skipMPD=true
    shift # past argument
    ;;
    --skipNSTA)
    skipNSTA=true
    shift # past argument
    ;;
    --skipSRS)
    skipSRS=true
    shift # past argument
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

NS3TOPO=topologies_${STA}_STA_10_AP/generated_topology_r${RUN}.ns3
AFTERTOPO=topologies_${STA}_STA_10_AP/auto_topology_r${RUN}.top

if [ "$enable5GHz" = true ] ; then
    NS3TOPO=topologies_${STA}_STA_10_AP/generated_5ghz_topology_r${RUN}.ns3
    AFTERTOPO=topologies_${STA}_STA_10_AP/auto_5ghz_topology_r${RUN}.top
fi

#Server
#NS3_PATH=${HOME}/ns-3-allinone/ns-3.33
NS3_PATH=${HOME}/ns-allinone-3.35/ns-3.35
SIM_PATH=${HOME}/after/AFTER_NEW

# Local
if [ "$localExec" = true ] ; then
    SIM_PATH=${HOME}/juan-windows/after/AFTER_NEW
fi

SCRIPT_PATH=$( cd -- "$( dirname -- "${BASH_SOURCE[0]}" )" &> /dev/null && pwd )

echo $SCRIPT_PATH

RESULTS_DIR=${SCRIPT_PATH}/heuristic_results_${flow_mode}/proposal-results-${STA}-STAs-N-${N}-a-${alpha}

mkdir -p ${SCRIPT_PATH}/heuristic_results_${flow_mode}
mkdir -p ${SCRIPT_PATH}/heuristic_results_${flow_mode}/proposal-results-${STA}-STAs-N-${N}-a-${alpha}
#mkdir -p topologies

cd $NS3_PATH

if [ "$topologyGeneration" = true ] ; then
    sleep .$[ ( $RANDOM % 99 ) + 1 ]s
    echo "Generating random topology using NS3..."
    ./waf --run "scratch/wireless-unified.cc --downlink=${downlink_txt} --distance=100 --autoGenerate=true --enable5GHz=${enable5GHz_txt} --useN5GHzMode=false --staNum=50 --apNum=10 --packetSize=1000 --interval=0.0004 --tracing=false --createTopoFile=${SCRIPT_PATH}/$AFTERTOPO --saveGenerated=${SCRIPT_PATH}/$NS3TOPO --etxOnly --setRun=$RUN" > ${SCRIPT_PATH}/proposal-results-N-${N}-a-${alpha}/debug_log_ns3_r${RUN}.txt 2>&1
fi


if [ "$skipHeuristics" = false ] ; then
    cd $SCRIPT_PATH
    echo "Evaluating best solution using GRH algorithms..."
    ${SIM_PATH}/evaluateSinglePathSetH2 -n ${N} -a ${alpha} ${downlink} ${noampdu} -s ${RUN} -ls -esf ${esf} -cbas -ea -v -p ${RESULTS_DIR}/best_solution_r${RUN}. $AFTERTOPO > ${RESULTS_DIR}/sim_results_r${RUN}.txt

    matchtext=Flows
    upper_part=$(sed -e "/$matchtext/,\$d" $NS3TOPO)

    #for f in ls -d proposal-results/best_solution_r$RUN.*proposal-results/best_solution_r$RUN.*; do 
    for f in $(ls -d ${RESULTS_DIR}/best_solution_r${RUN}.g*); do 
        #echo $f
        extension="${f##*.}"
        #echo $extension
        lower_part=$(cat ${f})

        echo -e "$upper_part\n$lower_part" > ${RESULTS_DIR}/topology_best_${extension}_r${RUN}.ns3

        cd $NS3_PATH

        j=0
        while true; do
            if [ $j -gt 10 ]; then
                echo "Maximum NS3 retrials achieved!"
                break;
            fi

            echo "Evaluating ${extension} best solution using NS3..."
            ./waf --run "scratch/wireless-unified.cc --enable5GHz=${enable5GHz_txt} --downlink=${downlink_txt} --useN5GHzMode=false --flowFile=${RESULTS_DIR}/topology_best_${extension}_r${RUN}.ns3 --createNodePosFile=${RESULTS_DIR}/plot_best_${extension}_r${RUN}.plt --tracing=false --flowsOnly=true --setRun=$((RUN+j))" > ${RESULTS_DIR}/ns3_result_${extension}_r${RUN}.txt 2>&1
        
            result="$(grep "Aggregated Throughput" ${RESULTS_DIR}/ns3_result_${extension}_r${RUN}.txt)"
            grep_retrial_return_code=$? 
            if [ $grep_retrial_return_code -eq 0 ]; then
                break
            fi
            echo "Retrying NS3 execution for R${RUN} + ${j}"
            j=$((j+1))
        done
        
        cd $SCRIPT_PATH
        gnuplot ${RESULTS_DIR}/plot_best_${extension}_r${RUN}.plt
    done
fi

sleep .$[ ( $RANDOM % 99 ) + 1 ]s

if [ "$skipNSTA" = false ] ; then
    cd $NS3_PATH
    #echo "Running NSTA ${K} times..."
    #for i in $(seq 1 ${K}); do
    i=1
    while true; do
        if [ $i -gt $mrl ]; then
            echo "Maximum NSTA run limit achieved"
            break;
        fi

        j=0
        while true; do
            if [ $j -gt 10 ]; then
                echo "Maximum NS3 retrials achieved!"
                break;
            fi

            echo "Running #${i} execution of NSTA..."
            ./waf --run "scratch/wireless-unified.cc --enable5GHz=${enable5GHz_txt} --useN5GHzMode=false --nstaMode=true --downlink=${downlink_txt} --flowFile=${SCRIPT_PATH}/$NS3TOPO --tracing=false --setRun=$((RUN+j)) --staOrderSeed=$i" > ${RESULTS_DIR}/nsta_result_r${RUN}_s${i}.txt 2>&1
            
            result="$(grep "Aggregated Throughput" ${RESULTS_DIR}/nsta_result_r${RUN}_s${i}.txt)"
            grep_retrial_return_code=$? 
            if [ $grep_retrial_return_code -eq 0 ]; then
                break
            fi
            echo "Retrying NS3 execution for R${RUN} + ${j}"
            j=$((j+1))
        done

        if [ $i -gt 1 ]; then
            cd $SCRIPT_PATH
            OUTPUT=$(python3 conf-interv-checker.py -d ${RESULTS_DIR}/ -p nsta -c $ci -r $RUN 2>&1)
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
fi

sleep .$[ ( $RANDOM % 99 ) + 1 ]s


if [ "$skipMPD" = false ] ; then
    cd $NS3_PATH
    #echo "Running MPD ${K} times..."
    #for i in $(seq 1 ${K}); do
    i=1
    while true; do
        if [ $i -gt $mrl ]; then
            echo "Maximum MPD run limit achieved"
            break;
        fi

        j=0
        while true; do
            if [ $j -gt 10 ]; then
                echo "Maximum NS3 retrials achieved!"
                break;
            fi

            echo "Running #${i} execution of MPD..."
            ./waf --run "scratch/wireless-unified.cc --enable5GHz=${enable5GHz_txt} --useN5GHzMode=false --mpdMode=true --downlink=${downlink_txt} --flowFile=${SCRIPT_PATH}/$NS3TOPO --tracing=false --setRun=$((RUN+j)) --staOrderSeed=$i" > ${RESULTS_DIR}/mpd_result_r${RUN}_s${i}.txt 2>&1

            result="$(grep "Aggregated Throughput" ${RESULTS_DIR}/mpd_result_r${RUN}_s${i}.txt)"
            grep_retrial_return_code=$? 
            if [ $grep_retrial_return_code -eq 0 ]; then
                break
            fi
            echo "Retrying NS3 execution for R${RUN} + ${j}"
            j=$((j+1))
        done

        if [ $i -gt 1 ]; then
            cd $SCRIPT_PATH
            OUTPUT=$(python3 conf-interv-checker.py -d ${RESULTS_DIR}/ -p mpd -c $ci -r $RUN 2>&1)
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
fi

if [ "$skipSRS" = false ] ; then
    cd $NS3_PATH
    i=0
    while true; do
        if [ $i -gt 10 ]; then
            echo "Maximum NS3 retrials achieved!"
            break;
        fi
        echo "Evaluating baseline using NS3..."
        ./waf --run "scratch/wireless-unified.cc --enable5GHz=${enable5GHz_txt} --downlink=${downlink_txt} --useN5GHzMode=false --flowFile=${SCRIPT_PATH}/$NS3TOPO --createNodePosFile=${RESULTS_DIR}/plot_baseline_r${RUN}.plt --tracing=false --flowsOnly=true --setRun=$((RUN+i))" > ${RESULTS_DIR}/ns3_result_base_r${RUN}.txt 2>&1
        result="$(grep "Aggregated Throughput" ${RESULTS_DIR}/ns3_result_base_r${RUN}.txt)"
        grep_return_code=$? 
        if [ $grep_return_code -eq 0 ]; then
            break
        fi
        echo "Retrying NS3 execution for R${RUN} + ${i}"
        i=$((i+1))
    done
    cd $SCRIPT_PATH
    gnuplot ${RESULTS_DIR}/plot_baseline_r${RUN}.plt
fi
