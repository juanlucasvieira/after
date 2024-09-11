RUN=1
STA=10
downlink=""
noampdu_txt="false"
noampdu="-na"
downlink_txt="false"
enable5GHz=false
enable5GHz_txt="false"
skipPBEEAFTER=false
skipSEAFTER=false
skipMAPE=false
skipNS3=false
flow_mode="uplink"
ampdu_mode="with_ampdu"

function printUsage()
{
  echo "USAGE: experiment_estimators_comparison.sh -r|--run <run_number> -s|--staNum <sta_number>"
  echo "Optional:"
  echo "-d Enables downlink"
  echo "--5GHz Enables 5GHz simulation"
  echo "--skipPBEEAFTER Skip PBE and E-AFTER"
  echo "--skipSEAFTER Skip SE-AFTER"
  echo "--skipMAPE Skip MAPE"
  echo "--skipNS3 Skip baseline simulation using NS3"
  echo "-na|--noampdu Disables A-MPDU in PBE and NS3"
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
    -s|--staNum)
    STA="$2"
    shift # past argument
    shift # past value
    ;;
    -d|--downlink)
    downlink="-d"
    downlink_txt="true"
    flow_mode="downlink"
    shift
    ;;
    -na|--noampdu)
    noampdu="-na"
    noampdu_txt="true"
    ampdu_mode="no_ampdu"
    shift
    ;;
    --5GHz)
    noampdu=""
    enable5GHz=true
    enable5GHz_txt="true"
    shift # past argument
    ;;
    --skipPBEEAFTER)
    skipPBEEAFTER=true
    shift # past argument
    ;;
    --skipSEAFTER)
    skipSEAFTER=true
    shift # past argument
    ;;
    --skipMAPE)
    skipMAPE=true
    shift # past argument
    ;;
    --skipNS3)
    skipNS3=true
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

NS3TOPO=topologies_${STA}_STA_10_AP/generated_topology_r${RUN}.ns3
AFTERTOPO=topologies_${STA}_STA_10_AP/auto_topology_r${RUN}.top
AFTERETXTOPO=topologies_${STA}_STA_10_AP/auto_topology_r${RUN}.etx
RESULTS_PATH="results_estimators_comparison_2ghz_${flow_mode}"

if [ "$enable5GHz" = true ] ; then
    NS3TOPO=topologies_${STA}_STA_10_AP/generated_5ghz_topology_r${RUN}.ns3
    AFTERTOPO=topologies_${STA}_STA_10_AP/auto_5ghz_topology_r${RUN}.top
    AFTERETXTOPO=topologies_${STA}_STA_10_AP/auto_5ghz_topology_r${RUN}.etx
    RESULTS_PATH="results_estimators_comparison_5ghz_${flow_mode}_${ampdu_mode}"
else
	if [ "$noampdu_text" = true ] ; then
    		echo "AMPDU is always disabled for 2GHz, please remove -na option."
    		exit
	fi
fi


#NS3_PATH=${HOME}/ns-3-allinone/ns-3.33
NS3_PATH=${HOME}/ns-allinone-3.35/ns-3.35
SIM_PATH=${HOME}/after
SCRIPT_PATH=$( cd -- "$( dirname -- "${BASH_SOURCE[0]}" )" &> /dev/null && pwd )

echo $SCRIPT_PATH

mkdir -p ${RESULTS_PATH}
mkdir -p ${RESULTS_PATH}/${STA}_STAs

#sleep .$[ ( $RANDOM % 2999 ) + 1 ]s

cd $NS3_PATH
#echo "Generating ETX file"
#./waf --run "scratch/wireless-unified.cc --flowFile=${SCRIPT_PATH}/$NS3TOPO --tracing=false --etxOnly --setRun=$RUN" > ${SCRIPT_PATH}/topologies_${STA}_STA_10_AP/debug_log_ns3_r${RUN}.txt 2>&1

cd $SCRIPT_PATH
#python ${SIM_PATH}/put_etx_on_topology.py -d1 topologies_${STA}_STA_10_AP/ -d2 topologies_${STA}_STA_10_AP/ -r ${RUN}
 
if [ "$skipPBEEAFTER" = false ] ; then
    echo "Evaluating R${RUN} using PBE (EXP) and E-AFTER (SIM)..." 
    ${SIM_PATH}/AFTER_NEW/evaluateSinglePathSetH2 -ea ${downlink} ${noampdu} -bo -v $AFTERTOPO > ${RESULTS_PATH}/${STA}_STAs/pbe_and_e_after_results_r${RUN}.txt
fi

if [ "$skipSEAFTER" = false ] ; then
    echo "Evaluating R${RUN} using E-AFTER (EXP) and SE-AFTER (SIM)..."
    ${SIM_PATH}/AFTER_NEW/evaluateSinglePathSetH2 -ea ${downlink} -fa -bo -v $AFTERTOPO > ${RESULTS_PATH}/${STA}_STAs/e_after_and_se_after_results_r${RUN}.txt
fi

if [ "$skipMAPE" = false ] ; then
    echo "Evaluating R${RUN} using OLD AFTER aka MAPE..."
    ${SIM_PATH}/AFTER_OLD/evaluateSinglePathSetH2 -bo ${downlink} -v $AFTERETXTOPO > ${RESULTS_PATH}/${STA}_STAs/old_after_results_r${RUN}.txt
fi

if [ "$skipNS3" = false ] ; then
    cd $NS3_PATH
    sleep .$[ ( $RANDOM % 2999 ) + 1 ]s

    i=0
    while true; do
        if [ $i -gt 10 ]; then
            echo "Maximum NS3 retrials achieved!"
            break;
        fi
        echo "Evaluating R${RUN} using NS3..."
        ./waf --run "scratch/wireless-unified.cc --flowFile=${SCRIPT_PATH}/$NS3TOPO --tracing=false --downlink=${downlink_txt} --disableMPDU=${noampdu_txt} --flowsOnly=true --enable5GHz=${enable5GHz_txt} --useN5GHzMode=${noampdu_txt} --setRun=$((RUN+i))" > ${SCRIPT_PATH}/${RESULTS_PATH}/${STA}_STAs/ns3_result_base_r${RUN}.txt 2>&1
        result="$(grep "Aggregated Throughput" ${SCRIPT_PATH}/${RESULTS_PATH}/${STA}_STAs/ns3_result_base_r${RUN}.txt)"
        grep_return_code=$? 
        if [ $grep_return_code -eq 0 ]; then
            break
        fi
        echo "Retrying NS3 execution for R${RUN} + ${i}"
        i=$((i+1))
    done
fi
