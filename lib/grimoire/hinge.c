// The program that runs scripts does what they ask of it in its `nf_deed`. This stands in for it in the tests of others.
__attribute__((weak)) unsigned nf_deed(unsigned long long at) { return 0; }
unsigned nf_do_deed(unsigned long long at) { return nf_deed(at); }
