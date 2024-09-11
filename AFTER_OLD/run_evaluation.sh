#!/bin/bash
topo=$1
r=$2
n=$3
a=$4

#./evaluateSinglePathSetH2 -n ${n} -a ${a} -ea auto-topology.top >> executions/exec_${n}_${a}_r${r}.txt
./evaluateSinglePathSetH2 -n ${n} -a ${a} -v -ea experiment/topologies/auto-topology-${topo}.top >> executions/exec_${n}_${a}_r${r}.txt
