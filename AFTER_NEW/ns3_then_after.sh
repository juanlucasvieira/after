n="10"
a="0.1"
r=$1
ns3dir=$2
dir=$(pwd)
#echo "$dir"
echo "Running ${r}..."
cd ${ns3dir}
#echo "AAA" | tee "$dir"/experiment/results/exec_${r}_random.txt;
#exit
./waf --run "scratch/wireless-unified.cc --distance=50 --flowFile=${ns3dir}/scratch/flows.cfg --tracing=false --createTopoFile=$dir/experiment/topologies/auto-topology-${r}.top --etxOnly --random --setRun=${r}" | grep "x=" >> $dir/experiment/results/exec_${r}_random.txt;
cd ${dir}
./evaluateSinglePathSetH2 -n ${n} -a ${a} -v -ea experiment/topologies/auto-topology-${r}.top >> $dir/experiment/results/exec_${r}_random.txt;