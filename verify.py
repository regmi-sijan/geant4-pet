"""Check the 1,000-event PET pilot artifact."""
import csv
import sys

with open(sys.argv[1], newline="") as stream:
    events = list(csv.DictReader(stream))
assert [int(row["event_id"]) for row in events] == list(range(1000))
pairs = 0
for row in events:
    pair = int(row["coincidence"])
    assert pair == int(int(row["fired_crystals"]) == 2)
    if pair:
        assert 0 <= int(row["crystal_a"]) < int(row["crystal_b"]) < 32
        assert min(float(row[k]) for k in ("energy_a_keV", "energy_b_keV")) >= 350
        pairs += 1
assert 0 < pairs < len(events)
print(f"{pairs} coincidences in {len(events)} events")
