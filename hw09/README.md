Run from hw09/:
- make: build tests/test_ht.
- make test: run the tests; prints PASS or FAIL for each test and exits nonzero on failure.
- make memcheck: run the tests under Valgrind to check memory errors and leaks.
- make clean: remove the test executable.
With 1000 buckets, multiples of 10 use only 100 bucket indices, so the 1000 keys form chains of 10 nodes.
With 1009 buckets, 10 and 1009 have no common factor, so these 1000 keys land in different buckets and the longest chain is 1.