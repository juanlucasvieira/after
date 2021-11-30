#!/bin/bash
topo=$1
r=$2
n=$3
a=$4
#f=$5
#z=$((n * f))
mkdir -p executions-lsc
#./evaluateSinglePathSetH2 -n ${n} -a ${a} -ea auto-topology.top >> executions/exec_${n}_${a}_r${r}.txt
#./evaluateSinglePathSetH2 -n ${n} -a ${a} ${topo} >> executions-grh-exp/exec_${n}_${a}_r${r}-grh-exp.txt
#./evaluateSinglePathSetH2 -n ${z} -a ${a} -ea -gsl ${n} ${topo} >> executions-grh-exp/exec_${n}_${a}_r${r}-grh-exp.txt
#./evaluateSinglePathSetH2 -n ${n} -a ${a} -ea -htl ${topo} >> executions-grh-exp/exec_${n}_${a}_r${r}-grh-exp.txt
./evaluateSinglePathSetH2 -n ${n} -a ${a} -lsc ${topo} >> executions-lsc/exec_${n}_${a}_r${r}-lsc.txt
