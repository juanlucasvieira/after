#!/bin/bash
topo=$1
r=$2
n=$3
a=$4
f=$5
#z=$((n * f))
mkdir -p executions-grh-exp-hybrid
#./evaluateSinglePathSetH2 -n ${n} -a ${a} -ea auto-topology.top >> executions/exec_${n}_${a}_r${r}.txt
#./evaluateSinglePathSetH2 -n ${n} -a ${a} ${topo} >> executions-grh-exp/exec_${n}_${a}_r${r}-grh-exp.txt
#./evaluateSinglePathSetH2 -n ${z} -a ${a} -ea -gsl ${n} ${topo} >> executions-grh-exp/exec_${n}_${a}_r${r}-grh-exp.txt
#./evaluateSinglePathSetH2 -n ${n} -a ${a} -ea -htl ${topo} >> executions-grh-exp/exec_${n}_${a}_r${r}-grh-exp.txt
./evaluateSinglePathSetH2 -n ${n} -a ${a} -ea -esf ${f} -ls ${topo} >> executions-grh-exp-hybrid/exec_${n}_${a}_r${r}-grh-exp.txt
