#!/bin/bash
#for r in {1..10..1}
#do
#	for n in {10..50..10}
#	do
#		for a in 0.1 0.2 0.3
#		do
#			./evaluateSinglePathSetH2 -n ${n} -a ${a} -ea auto-topology.top >> executions/exec_${n}_${a}_r${r}.txt;
#		done
#	done
#done
mkdir -p executions-no-after
max_rep=$1
cpu_usage=$2
topo=$3

parallel --bar --jobs $cpu_usage --halt now,fail=1 bash run_evaluation_no_after.sh $topo ::: $(seq ${max_rep}) ::: {10..50..10} ::: 0.1 0.2 0.3 

grep -r "Aggregated Throughput\|Aggregated SIM Throughput\|) Time\|Difference" executions-no-after/ >> summary.txt
sed -i 's/t:/t /g; s/://g; s/ Aggregated//g; s/ SIM//g; s/executions-no-after/executions/g; s/  / /g;' summary.txt
