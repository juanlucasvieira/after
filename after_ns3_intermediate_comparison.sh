RUN=1
NS3_PATH=$HOME/ns-3-allinone/ns-3.33
SCRIPT_PATH=$( cd -- "$( dirname -- "${BASH_SOURCE[0]}" )" &> /dev/null && pwd )
NS3TOPO=topologies/generated_topology_r${RUN}.ns3

function printUsage()
{
  echo "USAGE: run_experiment.sh -e|--experiment <experiment_id> [-p|--parallelism] [-u|--usage] <cpu_usage> [-r|--repetitions] <number_of_repetitions>"
}

while [[ $# -gt 0 ]]
do
key="$1"

case $key in
    -u|--cpuusage)
    cpu_usage="$2"
    shift # past argument
    shift # past value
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

function runExperiment()
{
RUN=$1
NS3_PATH=$2
SCRIPT_PATH=$3
NS3TOPO=$4
f=$5

matchtext=Flows
upper_part=$(sed -e "/$matchtext/,\$d" $NS3TOPO)

extension="${f##*.}"

lower_part=$(cat ${f})

echo -e "$upper_part\n$lower_part" > intermediate/topology_${extension}_r${RUN}.ns3

cd $NS3_PATH
echo "Evaluating ${extension} best solution using NS3..."
./waf --run "scratch/wireless-unified.cc --flowFile=${SCRIPT_PATH}/intermediate/topology_${extension}_r${RUN}.ns3 --createNodePosFile=${SCRIPT_PATH}/intermediate/plot_${extension}_r${RUN}.plt --tracing=false --flowsOnly=true --setRun=$RUN" > ${SCRIPT_PATH}/intermediate/ns3_result_${extension}_r${RUN}.txt 2>&1
cd $SCRIPT_PATH
gnuplot ${SCRIPT_PATH}/intermediate/plot_${extension}_r${RUN}.plt
}

#export -f runExperiment
#time parallel --bar --jobs $cpu_usage --halt now,fail=1 runExperiment $RUN $NS3_PATH $SCRIPT_PATH $NS3TOPO ::: $(ls -d intermediate/r${RUN}.grh_intermediate_n*)

for f in $(ls -d proposal-results/best_solution_r${RUN}.g*); do
	runExperiment $RUN $NS3_PATH $SCRIPT_PATH $NS3TOPO $f
done