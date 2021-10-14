#!/bin/bash
topo=$1
n=$2
a=$3
r=$4

#./evaluateSinglePathSetH2 -n ${n} -a ${a} -ea auto-topology.top >> executions/exec_${n}_${a}_r${r}.txt
./evaluateSinglePathSetH2 -n ${n} -a ${a} -v -ea experiment/topologies/auto-topology-${topo}.top >> executions/exec_${n}_${a}_r${r}.txt
