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
topo=$1

parallel --bar --jobs 80% --halt now,fail=1 bash run_evaluation.sh $topo ::: {10..50..10} ::: 0.1 0.2 0.3 ::: {1..10..1} 

grep -r "Throughput\|GRH-SIM Time\|GRH-EXP Time\|E-SIM (Partitioned) Time\|Difference" executions/ >> summary.txt
sed -i 's/(Partitioned) Time/Time/g; s/:/ /g; s/ Aggregated//g' summary.txt
