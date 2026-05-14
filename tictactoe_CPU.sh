#!/bin/bash

# cpu_player.sh
# Selects one random tic-tac-toe move from the available spaces passed in.
#
# Valid calls:
#   ./cpu_player.sh 1 2 3 4 5
#   ./cpu_player.sh "1 2 3 4 5"
#   ./cpu_player.sh "Open: 1 2 3 4 5"

spaces=()

for arg in "$@"; do
	for token in $arg; do
		if [[ "$token" =~ ^[1-9]$ ]]; then
			spaces+=("$token")
		fi
	done
done

if [[ ${#spaces[@]} -eq 0 ]]; then
	echo "ERROR: no available spaces provided" >&2
	exit 1
fi

random_index=$((RANDOM % ${#spaces[@]} ))

echo "${spaces[$random_index]}"
