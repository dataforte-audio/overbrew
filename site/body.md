A component-level solve of the two-transistor Percolator: a germanium
2N404A and a silicon 2N3565 in a DC series stack whose shared emitter node is
AC-grounded by C3, with local collector-base feedback around each device and
the coupling capacitors as trapezoidal companions.

The plugin solves the six unknowns of the network per sample with a damped
Newton iteration, after eliminating the linear input network. That is why it is
C++ rather than Faust: the netlist — two bipolar transistors with both
junctions, six diodes and the asymmetric 1N695 / 4k7 clipper — does not map
cleanly onto a dataflow graph.

HARMONICS and BALANCE are the original's two sliders. MODEL swaps between the
stock and Albini component sets, and CLIP selects the germanium clipper, the
silicon one, or none.

## Deviations

The DC operating points are calibrated to the published stock voltages (Q1
Veb 0.12 V, Q2 Vbe 0.57 V); there is a ~0.14 V offset at the emitter node, and
the Albini unit's Q2 base reading is internally inconsistent. The "lower
octave" some players report is not reproduced as a steady subharmonic — the
plugin claims the even harmonics and asymmetry, not an octave-down mode.
