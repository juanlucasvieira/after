#!/bin/bash
for n in {10..50..10}
do
	for a in 0.1 0.2 0.3
	do
		for r in {1..10..1}
		do
			./evaluateSinglePathSetH2 -n ${n} -a ${a} -ea auto-topology.top >> executions/exec_${n}_${a}_r${r}.txt;
		done
	done
done


