package main

import (
	"time"

	"headerphant/perfo/go/internal/bench"
)

func bench_append(count, capacity int) (time.Duration, uint64, bool) {
	var elapsed time.Duration
	var checksum uint64

	var values []uint64 = bench.NewArray[uint64](count)
	var vec *[]uint64 = bench.NewSlice[uint64](capacity)

	var start time.Time

	for i := range values {
		values[i] = uint64(i + 1)
	}

	// # APPEND WITH OR WITHOUT CAPACITY GROWTH #

	start = bench.Start()

	for i := range values {
		*vec = append(*vec, values[i])
	}

	elapsed = bench.Elapsed(start)

	// # LENGTH AND INSERTION ORDER AFTER APPEND #

	if len(*vec) != count {
		return 0, 0, false
	}

	for i := range *vec {
		if (*vec)[i] != values[i] {
			return 0, 0, false
		}

		checksum += (*vec)[i]
	}

	return elapsed, checksum, true
}

func bench_set(vec *[]uint64, indices []int, values []uint64) time.Duration {
	var start time.Time = bench.Start()

	for i := range indices {
		(*vec)[indices[i]] = values[i]
	}

	return bench.Elapsed(start)
}

func bench_get(vec *[]uint64, indices []int, output []uint64) time.Duration {
	var start time.Time = bench.Start()

	for i := range indices {
		output[i] = (*vec)[indices[i]]
	}

	return bench.Elapsed(start)
}

func access_values(set bool, count, capacity int) (time.Duration, uint64, bool) {
	var elapsed time.Duration
	var checksum uint64

	var values []uint64 = bench.NewArray[uint64](count)
	var indices []int = bench.NewArray[int](count)
	var output []uint64

	var vec *[]uint64
	var index int
	var value, expected uint64

	if !set {
		output = bench.NewArray[uint64](count)
	}

	vec = bench.NewSlice[uint64](capacity)

	// # ONE VISIT PER INDEX IN PERMUTED ORDER #

	for i := range values {
		values[i] = uint64(i + 1)
		index = (index*bench.INDEX_MULTIPLIER + bench.INDEX_INCREMENT) & (count - 1)
		indices[i] = index

		*vec = append(*vec, values[i])
	}

	// # INDEXED WRITES OR READS WITH A CLEARED DESTINATION #

	if set {
		clear(*vec)

		elapsed = bench_set(vec, indices, values)
	} else {
		clear(output)

		elapsed = bench_get(vec, indices, output)
	}

	for i := range indices {
		if set {
			value, expected = (*vec)[indices[i]], values[i]
		} else {
			value, expected = output[i], values[indices[i]]
		}

		if value != expected {
			return 0, 0, false
		}

		checksum += value
	}

	return elapsed, checksum, true
}

func bench_pop(count, capacity int) (time.Duration, uint64, bool) {
	const VALUE = 1

	var elapsed time.Duration
	var checksum uint64

	var vecs [][]uint64 = bench.NewArray[[]uint64](count)
	var indices []int = bench.NewArray[int](count)

	var index int
	var vec *[]uint64

	var start time.Time

	// # INDEPENDENT ONE-ELEMENT VECTORS #

	for i := range vecs {
		vecs[i] = make([]uint64, 0, capacity)

		index = (index*bench.INDEX_MULTIPLIER + bench.INDEX_INCREMENT) & (count - 1)
		indices[i] = index
	}

	for i := range vecs {
		vecs[i] = append(vecs[i], VALUE)
	}

	// # POP ONCE FROM EACH VECTOR IN PERMUTED ORDER #

	start = bench.Start()

	for i := range indices {
		vec = &vecs[indices[i]]
		*vec = (*vec)[:len(*vec)-1]
	}

	elapsed = bench.Elapsed(start)

	for i := range vecs {
		if len(vecs[i]) != 0 {
			return 0, 0, false
		}

		checksum++
	}

	return elapsed, checksum, true
}

func bench_run(op string, count, capacity int) (time.Duration, uint64, bool) {
	var set bool = op == "set"

	if op == "append" {
		return bench_append(count, capacity)
	}

	if op == "pop" {
		return bench_pop(count, capacity)
	}

	if set || op == "get" {
		return access_values(set, count, capacity)
	}

	return 0, 0, false
}

func main() {
	bench.Run(bench_run)
}
