D=/dev/input/event2; se() { sendevent $D $1 $2 $3; }
se 3 57 0; se 3 53 $1; se 3 54 $2; se 3 48 20; se 0 2 0; se 1 330 1; se 0 0 0; sleep 0.08; se 1 330 0; se 0 2 0; se 0 0 0
