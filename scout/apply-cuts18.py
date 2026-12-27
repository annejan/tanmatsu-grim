#!/usr/bin/env python3
"""Round 9, speed, third step: the state of the context between the draw calls of one present.
Upstream saves the whole state of the context before every draw call that it replays, sets the
call's state, draws, and sets the saved state again: three passes over some 70 fields for each
face of a model. Within an unbroken row of rasterisation calls the state is now saved once and
put back once at the end of the row, and a call that has the state and the clip rectangle of
the call before it sets nothing. Every call still draws under its own full state.
usage: apply-cuts18.py <patched dir>"""
import sys
P = sys.argv[1]
def edit(path, fn):
    s = open(path).read(); s = fn(s); open(path, "w").write(s)
def sub(s, old, new):
    assert s.count(old) == 1, (old, s.count(old))
    return s.replace(old, new)

def header(s):
    return sub(s, "	RasterizationState captureState() const;\n", "	RasterizationState captureState() const;\n	static void scoutRun(bool on); // scout: a row of calls in presentBufferDirtyRects\n	static void scoutEndRow();\n	static RasterizationState &scoutSaved();\n")
edit(P + "/graphics/tinygl/zdirtyrect.h", header)

def cpp(s):
    s = sub(s, """void RasterizationDrawCall::execute(bool restoreState, const Common::Rect *clippingRectangle) const {
	GLContext *c = gl_get_context();

	RasterizationDrawCall::RasterizationState backupState;
	if (restoreState) {
		backupState = captureState();
	}
	applyState(*_state, clippingRectangle);
""", """// scout: one present replays its draw calls in a row. The state of the context is saved at the
// first rasterisation call of a row and put back when the row ends (another kind of call, or the
// end of the present); a call with the state and clip rectangle of the one before sets nothing.
static bool s_scoutRun;
static const RasterizationDrawCall *s_scoutRowLast;

void RasterizationDrawCall::scoutRun(bool on) {
	scoutEndRow();
	s_scoutRun = on;
}

void RasterizationDrawCall::execute(bool restoreState, const Common::Rect *clippingRectangle) const {
	GLContext *c = gl_get_context();

	static const RasterizationDrawCall::RasterizationState *rowApplied;
	static Common::Rect rowClip;
	RasterizationDrawCall::RasterizationState backupState;
	if (restoreState && s_scoutRun && clippingRectangle) {
		if (!s_scoutRowLast) {
			scoutSaved() = captureState();
			rowApplied = nullptr;
		}
		s_scoutRowLast = this;
		restoreState = false;
		if (rowApplied != _state || rowClip != *clippingRectangle) {
			applyState(*_state, clippingRectangle);
			rowApplied = _state;
			rowClip = *clippingRectangle;
		}
	} else {
		if (restoreState) {
			backupState = captureState();
		}
		applyState(*_state, clippingRectangle);
	}
""")
    s = sub(s, "RasterizationDrawCall::RasterizationState RasterizationDrawCall::captureState() const {", """void RasterizationDrawCall::scoutEndRow() {
	if (s_scoutRowLast) {
		const RasterizationDrawCall *last = s_scoutRowLast;
		s_scoutRowLast = nullptr;
		last->applyState(scoutSaved(), nullptr);
	}
}

RasterizationDrawCall::RasterizationState &RasterizationDrawCall::scoutSaved() {
	static RasterizationState saved;
	return saved;
}

RasterizationDrawCall::RasterizationState RasterizationDrawCall::captureState() const {""")
    s = sub(s, """		// Execute draw calls.
		for (auto &drawCall : _drawCallsQueue) {
			Common::Rect drawCallRegion = drawCall->getDirtyRegion();
""", """		// Execute draw calls.
		RasterizationDrawCall::scoutRun(true);
		for (auto &drawCall : _drawCallsQueue) {
			Common::Rect drawCallRegion = drawCall->getDirtyRegion();
			if (drawCall->getType() != DrawCall::DrawCall_Rasterization)
				RasterizationDrawCall::scoutEndRow();
""")
    s = sub(s, """					drawCall->execute(true, &dirtyRegion);
				}
			}
		}
""", """					drawCall->execute(true, &dirtyRegion);
				}
			}
		}
		RasterizationDrawCall::scoutRun(false);
""")
    return s
edit(P + "/graphics/tinygl/zdirtyrect.cpp", cpp)
