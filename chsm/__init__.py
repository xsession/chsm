"""CHSM: draw hierarchical state machines, check and simulate them, and generate their code.

    drawing      the drawing files (HTML with the model inside)
    hsm          the parser of the labels and the flattened machine (the intermediate form of the templates)
    project      code from a drawing: built-in targets, and the jobs of a .chsm folder
    check        what is wrong with a drawing
    simulate     runs a drawing the way the generated code does
    qmodel       the QModel-1 text of QM and ai-statechart, read and written
    service      everything above as the API of the editor (web/)
"""
__version__ = "1.0.0"
