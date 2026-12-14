"""CHSM: draw hierarchical state machines, check and simulate them, and generate their code.

    drawing      the drawing files (HTML with the model inside)
    hsm          the parser of the labels and the flattened machine (the intermediate form of the templates)
    project      code from a drawing: built-in targets, and the jobs of a .chsm folder
    languages    the machine as the templates of the programming languages need it
    check        what is wrong with a drawing
    simulate     runs a drawing the way the generated code does
    layout       places states and routes transitions
    edit         the edits of the linear view
    qmodel       the QModel-1 text of QM and ai-statechart; convert: to a drawing and back
    live         what a running machine reports: serial, socket, memory
    service      everything above as the API of the editor (web/); server: that editor on its own
"""
__version__ = "1.0.0"
