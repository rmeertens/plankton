# SPDX-License-Identifier: MPL-2.0
"""What the web page says about each world, in the order ENV goes through them. For each world:
  id, name, kind    kind is the few words under the name in the picker
  what              one or two sentences: what you see and hear
  steps             "Try this": what to do first, with the mouse, on the large screen or the buttons under it
  quick             those buttons: (label, control, value). A control of the panel by its label; value is None to press a
                    button, or the clicks to turn a knob
  controls          every control that does something of its own in this world: (control, what it does)
COMMON is what is the same in all worlds."""

COMMON = [
    ("ENV", "Goes to the next world"),
    ("PLAY", "Starts or stops"),
    ("SAVE", "Keeps all the worlds for the next time you switch on"),
    ("MASTER", "Volume"),
]

SCALE = ("PRESETS", "Scale")
OCTAVE = ("OCT- and OCT+", "Octave down or up")
HOME = ("HOME", "Back to the start")
KEY_TEMPO = ("ALGORITHM", "Key. With GLO held: tempo")
TEMPO_KEY = ("ALGORITHM", "Tempo. With GLO held: key")

WORLDS = [
    dict(
        id="arrows", name="Arrows", kind="Plankton on a grid",
        what="Four plankton follow the arrows, each at its own speed and with its own sound. Every cell is a note, low at "
             "the bottom and high at the top.",
        steps=["Click a cell to turn its arrow, and watch the plankton take a new way.",
               "Press Shuffle for a new set of arrows.",
               "On the panel below, turn KNOB1 to KNOB4 to change how fast each plankton swims."],
        quick=[("Turn left", "SELECT", -1), ("Turn right", "SELECT", 1), ("Shuffle", "ARP", None)],
        controls=[
            ("Keys", "The 25 keys from the left pick a cell, bottom left to top right, play it, and turn its arrow 45 degrees"),
            ("SELECT", "Turns the arrow, 45 degrees a click, both ways"),
            ("KNOB1", "Speed of the whale, a warm swell: off, 1 bar, 1/2, 1/4, 1/16"),
            ("KNOB2", "Speed of the jellyfish, an electric piano"),
            ("KNOB3", "Speed of the turtle, a marimba"),
            ("KNOB4", "Speed of the shrimp, a glass pluck"),
            ("ARP", "Shuffles the arrows"), ("SEQ", "Swaps back to the arrows from before"),
            TEMPO_KEY, SCALE, OCTAVE, HOME]),
    dict(
        id="leaves", name="Leaves", kind="Fish bounce off a tree",
        what="A launcher shoots fish at a tree. Every bounce off a leaf plays its note and turns the leaf a bit redder, "
             "until it slowly goes green again.",
        steps=["Click a leaf to pick it and hear its note.",
               "Turn it, so the fish bounce another way.",
               "On the panel below, KNOB1 changes the leaf's length, and KNOB2 to KNOB4 aim and time the launcher."],
        quick=[("Turn left", "SELECT", -1), ("Turn right", "SELECT", 1), ("Shuffle", "ARP", None)],
        controls=[
            ("Keys", "The white keys F G A B C D pick a leaf, bottom left to top right, and play it"),
            ("SELECT", "Turns the leaf, 5 degrees a click"),
            ("KNOB1", "The leaf's length, and its note: longer is lower"),
            ("KNOB2", "The launcher's angle"), ("KNOB3", "The launcher's speed"),
            ("KNOB4", "How often it launches: off, 1 bar, 1/2, 1/4, 1/16"),
            ("SEL", "Sound: whale, jellyfish, turtle or shrimp"),
            ("ARP", "Shuffles the leaves"), ("SEQ", "Swaps back to the leaves from before"),
            KEY_TEMPO, SCALE, OCTAVE, HOME]),
    dict(
        id="birds", name="Birds", kind="Drones shot at a castle",
        what="Shoot birds at a castle. Each one drones while it flies: a steeper angle is a higher note, more speed a more "
             "intense drone.",
        steps=["Click one of the six birds at the bottom of the screen to shoot it.",
               "Press Keep firing to have the picked bird fly again and again.",
               "Pick the next bird and do the same, to layer their drones."],
        quick=[("Next bird", "SELECT", 1), ("Keep firing", "KNOB4", 1), ("Stop firing", "KNOB4", -1), ("Shuffle", "ARP", None)],
        controls=[
            ("Keys", "The white keys F G A B C D shoot birds 1 to 6. The same keys an octave higher switch that bird on or off: "
                     "a bird that is on fires again and again"),
            ("SELECT", "Picks one of the six birds"),
            ("KNOB1", "The picked bird's angle, and its note: steeper is higher"),
            ("KNOB2", "Its volume"),
            ("KNOB3", "Its speed, and how intense its drone is. With GLO held: how long all flights take"),
            ("KNOB4", "On or off: whether it fires by itself. With GLO held: how long all drones ring on after landing"),
            ("SEL", "The picked bird's drone: hum, reed, organ, glass, growl or choir"),
            ("ARP", "Shuffles the angles and speeds"), ("SEQ", "Swaps back to those from before"),
            KEY_TEMPO, SCALE, OCTAVE, HOME]),
    dict(
        id="racer", name="ArpegiRacer", kind="Five racing arpeggios",
        what="A bird, a runner, a car, a boat and a mole play the same chord as five arpeggios, each at its own speed. Every "
             "star, step, post, wave crest and gem is a note.",
        steps=["They all start standing still. Press Faster to set the mole off.",
               "Press Next racer, then Faster again, to add another.",
               "Click the screen to change the chord: further right is higher."],
        quick=[("Faster", "KNOB4", 1), ("Slower", "KNOB4", -1), ("Next racer", "SEL", None)],
        controls=[
            ("Keys", "One key: the scale's chord on it. Several held together: just those notes. Either ends the tour of chords"),
            ("SELECT", "Picks the racer: bird, runner, car, boat or mole"),
            ("KNOB1", "The picked racer's instrument, one of nine"),
            ("KNOB2", "Its loudness; at zero it stands still"),
            ("KNOB3", "Its pattern: up, down, up and down, skip, random"),
            ("KNOB4", "Its speed, off to 1/32"),
            ("SEL", "The next racer"),
            ("ARP", "The picked racer's octaves, 1 to 3"), ("SEQ", "The tour of four chords, on or off"),
            TEMPO_KEY, SCALE, OCTAVE, HOME]),
    dict(
        id="flowers", name="FlowerGrow", kind="Bees on water lilies",
        what="Every key plays a soft tone that flies off as a bee. It lands on one of four water lilies, which answers with "
             "tones of its own.",
        steps=["Click the water to let a bee out: further right is a higher tone.",
               "Click a flower to pick it, then open or close it. A closed one keeps the bee inside asleep.",
               "Too many bees? Send the last one away, or clear them all.",
               "On the panel below, KNOB1 to KNOB4 change its size, how far it opens, its petals and its kind."],
        quick=[("Open or close the flower", "SEL", None), ("Shuffle", "ARP", None), ("Send the last bee away", "REC", None), ("Clear all bees", "HOME", None)],
        controls=[
            ("Keys", "Each plays a soft tone that turns into a bee, eight at most"),
            ("SELECT", "Picks one of the four water lilies"),
            ("KNOB1", "The picked flower's size, and its note: bigger is lower"),
            ("KNOB2", "How far it is open. Closed, bees only knock on it, and one inside sleeps"),
            ("KNOB3", "Its petals, 3 to 8: the tones a bee gets out of it"),
            ("KNOB4", "Its kind, and its sound: red, white, blue, gold, pink, violet"),
            ("SEL", "Opens or closes the picked flower"),
            ("ARP", "Shuffles the flowers"), ("SEQ", "Swaps back to the flowers from before"),
            ("REC", "Sends the last bee out away again. Held with a key: that key's bees. Held for three seconds: all of them, "
                    "after a countdown; let go sooner and they stay"),
            KEY_TEMPO, SCALE, OCTAVE, ("HOME", "Back to the start, and clears the bees")]),
    dict(
        id="frogbeat", name="Frogbeat", kind="A drum machine",
        what="A frog crosses the road once a bar. Every drum you play becomes a car that comes by again at that place in the "
             "loop, and the frog finds its way between them.",
        steps=["Press Make up a beat to hear one straight away.",
               "Click the road to add drums of your own. The lower half plays kicks, snares and hats, the upper half other percussion.",
               "Take the last drum away again, or change the kit."],
        quick=[("Make up a beat", "ARP", None), ("Take the drum away", "REC", None), ("Next kit", "PRESETS", 1)],
        controls=[
            ("Keys", "Each key plays a drum and puts a car where you play it. White: kick, snare, clap, hat, open hat, tom, bell, "
                     "shaker, rim, clave, conga, floor tom, tambourine, ride, crash, zap. Black: kick 2, snare 2, snap, hat 2, "
                     "tom 2, shaker 2, block, conga 2, kick 3, hat 3, snare 3"),
            ("SELECT", "Picks the drum. With GLO held: moves the white frame through the loop"),
            ("KNOB1", "The picked drum's pitch"), ("KNOB2", "Its loudness"),
            ("KNOB3", "The metronome: when the road is empty, on, off"),
            ("KNOB4", "The loop: 1, 2 or 4 bars. A longer one starts as a copy"),
            ("SEL", "Puts the picked drum in the white frame, or takes it out"),
            ("REC", "Takes the picked drum's cars away. Held with a drum's key: that drum's. Held for three seconds: everything, "
                    "after a countdown; let go sooner to keep it all"),
            ("ARP", "Makes up a beat. With GLO held: clears the road"),
            ("SEQ", "Brings back what was there, or what was taken away"),
            ("PRESETS", "Drum kit: studio, electro, jungle, boom, lo-fi, chiptune, latin, kitchen, pond"),
            ("ALGORITHM", "Tempo. With GLO held: swing"),
            ("OCT- and OCT+", "A shorter or longer loop"), HOME]),
]
