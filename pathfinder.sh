for f in $(find . -name FreeRTOSConfig.h); do
  echo "---- $f ----"
  grep -n "configUSE_PREEMPTION\|configUSE_TIME_SLICING" "$f" || echo "(not defined here)"
done
