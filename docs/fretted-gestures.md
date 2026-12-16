# Fretted gestures

## Choosing an attack

The roll checks the sounding contact on the destination string, including a preceding strum.
A dead note breaks the connection. The existing 60 ms grace period accommodates small timing gaps.
Legato requires a change of fret. The editor asks the GRM hand model whether both stops fit at once
on the instrument's scale. At 648 mm, frets 8 and 2 cost 15.34 against a budget of 4. Frets 16 and
10 cost 2.37. The same six-fret interval therefore gives different results. A slide can shift the
whole hand. Open strings and a pull-off from a higher two-hand tap need no simultaneous stretch
between two fretting fingers.

[Burns, section 2.1](https://www.idmil.org/wp-content/uploads/2021/02/AnneMarieBurns_MAthesis.pdf#page=24)
and [Grozman and Norman](https://www.csc.kth.se/utbildning/kth/kurser/DD143X/dkand13/Group7Anders/final/Vladimir.Grozman.Christopher.Norman.report.pdf#page=11)
motivate a position-dependent reach check. The budget belongs to this instrument model. Individual
reach, thumb position and unusual fingerings vary.

**Tap** is a new arrival on a fretted string. A previous note, silence, a dead note or another tap
can precede it. Two taps can skip a string because neither requires a pick sweep. The editor checks
up to four simultaneous tapping contacts separately from the fretting hand. This is a simplified
two-hand assignment. It does not plan a complete fingering across the phrase.
[Vallejo, section 5.01](https://pure.hud.ac.uk/files/71004866/Vallejo_thesis.pdf#page=36)
describes the attack and [Stanley Jordan](https://www.stanleyjordan.com/Technique/starting.html)
explains independent two-handed playing.

Older rolls retain the implicit tap when a legato starts from silence. An explicit tap has its own
saved attack value (3). The Guitar Pro 3 to 5 reader recognises the tapping beat effect on fretted
notes. See the [PyGuitarPro reader](https://pyguitarpro.readthedocs.io/en/stable/_modules/guitarpro/gp3.html).

## From contact to sound

`core/finger_response.hpp` solves grip, rise time, return time, sliding speed, retention and friction
for each string from finger force, mass, tension and wave impedance. The audio thread uses the solved
coefficients. The compiler follows the player's phrasing and tracks residual effort per string.
The current recovery model does not track the identity of each finger across strings.

The finger accelerates and slows along a half-cosine path. The solved speed is the peak
of the unconstrained trajectory. Short notes can compress the travel time. At each wire, the engine carries the
remaining vibration to the new speaking length. The moving contact excites the string there. On a
wound string the roll's winding interaction also drives transverse modes, so a magnetic pickup can
hear the resulting vibration. Switching off finger noises suppresses the extra wire excitation.
Under sustained pressure the pad deflects the short span between adjacent fret wires.
For distances a and b from the contact to the two supports, small slopes give an effective
compliance length a b / (a + b). The GRM network solves the transferred slope from the ratio
of normal pressure force to tension and the pad transfer coefficient. The normal and drag
displacements combine in quadrature. A single modal excitation then drives the string.
No independent force pulse is added to the soundboard. This matters when several contacts
occur close together. A short pulse at every wire made the previous version crackle.

For wound slides, the contact edge is limited to one turn of the winding, using the pitch
solved by the squeak network. The contact unloads over the time required to cross a pad edge.
The effective edge width and the combination in quadrature are modelling choices.

The tap travel ratio of 1.6 and effective contact distance of 0.32 mm are modelling assumptions.
The displacement on landing is bounded by the action. These parameters need further measurement.

[Pakarinen, Penttinen and Bank](https://aaltodoc.aalto.fi/server/api/core/bitstreams/475276ab-f408-4ef4-a46f-5528bb8ca63d/content#page=2)
describe the speed dependence of handling noise on wound strings.
[Bilbao et al.](https://www.research.ed.ac.uk/files/470239305/BilbaoEtal2024RealTimeGuitarSynthesis.pdf)
study string, finger and fret collisions. GRM Guitar approximates contact at discrete wires using
modal transfer. It does not reproduce the full distributed collision simulation in that paper.

## Checking the acoustic slide

Listen to the [pressure demonstration at 1:51](https://www.youtube.com/watch?v=8zrfn-Qc3VQ&t=111s)
and [low E exercise at 4:24](https://www.youtube.com/watch?v=8zrfn-Qc3VQ&t=264s).
In the acoustic rig, play D frets 2 to 4, then low E 1 to 3, with one attack per pair.
Listen for a brief rub while the note continues to ring. Then slide 8 to 2 and back on the
A, G and B strings at 120 bpm. The last string is plain. The intervals are listening examples,
not a transcription or a spectral fit. No audio from the video is included.
`test_articulations` checks the pressure relation, absence of an independent bridge knock,
contact release, fast slides and agreement between seven-sample blocks and one 512-sample block.

## Listening comparison

At 120 bpm, play 2 to 8 to 3 on the A string, then 5 to 10 on G. Follow with 7, 9, two taps at 12,
then 7 and 5 on G. Use the lead rig with humanisation off. Compare the dry magnetic signal at
matched RMS, listening for wire crossings, the second tap and continuity through the pull-offs.
The earlier engine used implicit legato for both taps. The new take asks for both attacks explicitly.

The listening references were the Carvin plexiglass 1_1 examples for slide, hammer-on, pull-off
and tapping from the [electric guitar technique dataset](https://doi.org/10.5281/zenodo.10075352)
([recording protocol](https://pmc.ncbi.nlm.nih.gov/articles/PMC10698518/)). They use different
phrases and signal chains. They serve as listening references only. No recorded audio enters the synth.
