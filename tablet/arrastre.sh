D=/dev/input/event2; se() { sendevent $D $1 $2 $3; }
X=300; Y=${1:-750}; F=${2:-250}
se 3 57 0; se 3 53 $X; se 3 54 $Y; se 3 48 20; se 0 2 0; se 1 330 1; se 0 0 0
while [ $Y -gt $F ]; do Y=$((Y-50)); se 3 57 0; se 3 53 $X; se 3 54 $Y; se 3 48 20; se 0 2 0; se 0 0 0; sleep 0.02; done
se 1 330 0; se 0 2 0; se 0 0 0
