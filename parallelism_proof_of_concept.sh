N=5
alpha=0.2
esf=0
RUN=1
SIM_PATH=${HOME}/after
jobs=80%

while [[ $# -gt 0 ]]
do
key="$1"

case $key in
    -p|--parallelism)
    parallelism=true
    shift # past argument
    ;;
    -n)
    N="$2"
    shift # past argument
    shift # past value
    ;;
    -a)
    alpha="$2"
    shift # past argument
    shift # past value
    ;;
    -e)
    esf="$2"
    shift # past argument
    shift # past value
    ;;
    -j)
    jobs="$2"
    parallelism=true
    shift # past argument
    shift # past value
    ;;
    -r)
    RUN="$2"
    shift # past argument
    shift # past value
    ;;
    *)    # unknown option
    POSITIONAL+=("$1") # save it in an array for later
	  echo "Unknown option: $1"
    echo "Available options: -p -n <iterations> -a <alpha> -e <elite_set_factor> -r <run_number>"
    shift # past argument
	exit
    ;;
esac
done

function runExperiment()
{
  SIM_PATH=$1
  alpha=$2
  esf=$3
  AFTERTOPO=$4
  RUN=$5
  real_n=$6
  fake_n=$7
  jobs=$8
  seed=$(($RUN + $fake_n))
  #${SIM_PATH}/evaluateSinglePathSetH2 -n 1 -a ${alpha} -ls -esf ${esf} -ea -fa -v -p experiment-parallelism-N-${real_n}-a-${alpha}/solution_r${RUN}_n${fake_n}. $AFTERTOPO > experiment-parallelism-N-${real_n}-a-${alpha}/results_r${RUN}_n${fake_n}.txt
  ${SIM_PATH}/AFTER_NEW/evaluateSinglePathSetH2 -n 1 -a ${alpha} -s ${seed} -ls -ea -v -p ${SIM_PATH}/experiment-parallelism-N-${real_n}-a-${alpha}-${jobs}\%/solution_r${RUN}_n${fake_n}. $AFTERTOPO > ${SIM_PATH}/experiment-parallelism-N-${real_n}-a-${alpha}-${jobs}\%/results_r${RUN}_n${fake_n}.txt
}

mkdir -p ${SIM_PATH}/experiment-parallelism-N-${N}-a-${alpha}-${jobs}\%

AFTERTOPO=topologies/auto_topology_r${RUN}.top

start=`date +%s.%N`

if [ "$parallelism" = true ]; then
  export -f runExperiment
  parallel --jobs ${jobs}\% runExperiment $SIM_PATH $alpha $esf $AFTERTOPO $RUN ${N} ::: $(seq 1 ${N}) ::: $jobs

else
	for i in $(seq 1 ${N}); do
		runExperiment $SIM_PATH $alpha $esf $AFTERTOPO $RUN ${N} $i
	done
fi

end=`date +%s.%N`
runtime=$( echo "$end - $start" | bc -l )
echo $runtime

python3 parallelism_process.py -d ${SIM_PATH}/experiment-parallelism-N-${N}-a-${alpha}-${jobs}\% -n ${N} -a $alpha -r $RUN -t $runtime
