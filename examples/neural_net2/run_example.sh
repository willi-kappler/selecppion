#!/usr/bin/env bash

EXECUTABLE="../../builddir/neural_net2_example"

run_1() {
    # Start 6 nodes:
    $EXECUTABLE --prefix "1_1_" -i 10000 -m 1 -t 1 &
    sleep 1
    $EXECUTABLE --prefix "2_1_b_" -i 10000 -m 1 -t 1 -b 10 &
    sleep 1
    $EXECUTABLE --prefix "3_1_b_" -i 10000 -m 1 -t 1 -b 20 &
    sleep 1
    $EXECUTABLE --prefix "4_1_b_" -i 10000 -m 1 -t 1 -b 30 &
    sleep 1
    $EXECUTABLE --prefix "5_1_b_" -i 10000 -m 1 -t 1 -b 40 &
    sleep 1
    $EXECUTABLE --prefix "6_1_r_" -i 10000 -m 1 -t 1 -r &
}

run_2() {
    # Start 6 nodes:
    $EXECUTABLE --prefix "1_1_" -i 10000 -m 1 -t 1 &
    sleep 1
    $EXECUTABLE --prefix "2_1_b_" -i 10000 -m 1 -t 1 -b 10 &
    sleep 1
    $EXECUTABLE --prefix "3_1_b_" -i 10000 -m 1 -t 1 -b 20 &
    sleep 1
    $EXECUTABLE --prefix "4_1_b_" -i 10000 -m 1 -t 1 -b 30 &
    sleep 1
    $EXECUTABLE --prefix "5_1_b_" -i 10000 -m 1 -t 1 -b 40 &
    sleep 1
    $EXECUTABLE --prefix "6_1_r_" -i 10000 -m 1 -t 1 -r &
}

# Start the server:
$EXECUTABLE --server &
sleep 1

run_1
sleep 1
echo ""
