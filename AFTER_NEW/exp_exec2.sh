#!/bin/bash
n="10"
a="0.1"
ns3dir=$1
dir=$2
#dir=$(echo "${d// /\\ }")
mkdir experiment
mkdir experiment/topologies
mkdir experiment/results
#bash ns3_then_after.sh 1 ${ns3dir} $dir
#bash ns3_then_after.sh 2 ${ns3dir} $dir
parallel --bar --jobs 80% --halt now,fail=1 bash ns3_then_after.sh ::: {1..100} ::: ${ns3dir} ::: $dir
grep -Ri "Throughput\|Difference" experiment/results/ >> experiment/summary.txt
