#!/bin/bash
n="10"
a="0.1"
ns3dir=$1
dir=$(pwd)
mkdir experiment
mkdir experiment/topologies
mkdir experiment/results
for r in {1..100..1}
do
	echo "Running ${r}..."
	cd ${ns3dir}
	./waf --run "scratch/wireless-unified.cc --distance=50 --flowFile=${ns3dir}/scratch/flows.cfg --tracing=false --createTopoFile=${dir}/experiment/topologies/auto-topology-${r}.top --etxOnly --random --setRun=${r}" | grep "x=" >> ${dir}/experiment/results/exec_${r}_random.txt;
	cd ${dir}
	./evaluateSinglePathSetH2 -n ${n} -a ${a} -v -ea experiment/topologies/auto-topology-${r}.top >> experiment/results/exec_${r}_random.txt;
done
grep -Ri "Throughput\|Percentage" ${dir}/experiment/results/ >> ${dir}/experiment/summary.txt
