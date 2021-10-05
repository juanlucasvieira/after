#!/bin/bash
n="10"
a="0.1"
for r in {1..100..1}
do
	cd /home/juan/Documents/ns-allinone-3.33/ns-3.33/
	./waf --run "scratch/wireless-unified.cc --distance=50 --flowFile=/home/juan/Documents/ns-allinone-3.33/ns-3.33/scratch/flows.cfg --tracing=false --createTopoFile=/home/juan/after/AFTER_NEW/auto-topology.top --etxOnly --random --setRun=${r}" | grep "x=" >> /home/juan/after/AFTER_NEW/random_executions/execs_random.txt;
	cd /home/juan/after/AFTER_NEW/
	./evaluateSinglePathSetH2 -n ${n} -a ${a} -ea auto-topology.top | grep "hroughput\|Percentage">> random_executions/execs_random.txt;
done
