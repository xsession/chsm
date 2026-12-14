import { Gui } from './gui.mjs';

/** The hierarchical drawing: what the mouse, the fingers and the keys do to it. */
export class DrawingView {
	constructor(editor) {
		this.editor = editor;
		this.gui = new Gui();
		this.drag_data = {};
		this.resize_data = {};
		this.tr_draw_data = {};
		this.mouse_pos = [0, 0];
		this.marked = [];
		this.state = this.idle_state;

		window.addEventListener('mousemove', (event) => {
			this.mouse_pos = this.gui.get_absolute_pos(event);
			if (this.pan) {
				this.gui.view.translate = [this.pan[0] + event.clientX, this.pan[1] + event.clientY];
				this.gui.set_transform();
			} else this.dispatch('MOUSEMOVE', event);
		});
		window.addEventListener('mouseup', (event) => {
			this.pan = null;
			this.gui.svg.classList.remove('panning');
			this.dispatch('MOUSEUP', event);
		});
		this.gui.svg.addEventListener('mousedown', (event) => {
			const { target } = event;
			if (event.ctrlKey && !event.button) this.dispatch('DRAWING_CTRL_MDOWN', event);
			else if (event.button === 1 || (!event.button && (target === this.gui.svg || target.classList.contains('state_body')) && this.state === this.idle_state)) {
				const [x, y] = this.gui.view.translate;
				this.pan = [x - event.clientX, y - event.clientY];
				this.panned = [event.clientX, event.clientY];
				this.gui.svg.classList.add('panning');
				event.preventDefault();
			}
		});
		this.gui.svg.addEventListener('click', (event) => {
			const far = this.panned && Math.hypot(event.clientX - this.panned[0], event.clientY - this.panned[1]) > 4;
			this.panned = null;
			if (!far) this.dispatch('CLICK', event);
		});
		this.gui.svg.addEventListener('wheel', (event) => {
			event.preventDefault();
			if (event.ctrlKey || event.metaKey) this.zoom(Math.exp(-event.deltaY / 400), event);
			else {
				const [dx, dy] = event.shiftKey && !event.deltaX ? [event.deltaY, 0] : [event.deltaX, event.deltaY];
				this.gui.view.translate = [this.gui.view.translate[0] - dx, this.gui.view.translate[1] - dy];
				this.gui.set_transform();
			}
		}, { passive: false });
		this.touches();
	}

	get model() { return this.editor.model; }

	/** One finger moves what it touches, or the paper; two fingers zoom. */
	touches() {
		const { svg } = this.gui, middle = (t) => ({ clientX: (t[0].clientX + t[1].clientX) / 2, clientY: (t[0].clientY + t[1].clientY) / 2 });
		let apart = 0, last = null, held = null;
		const as_mouse = (type, touch, target) => target.dispatchEvent(new MouseEvent(type, { bubbles: true, cancelable: true, clientX: touch.clientX, clientY: touch.clientY }));
		svg.addEventListener('touchstart', (event) => {
			const t = event.touches;
			if (t.length === 2) {
				apart = Math.hypot(t[0].clientX - t[1].clientX, t[0].clientY - t[1].clientY);
				last = middle(t);
				held = null;
			} else if (t.length === 1) held = { target: event.target, start: t[0], moving: false };
		}, { passive: true });
		svg.addEventListener('touchmove', (event) => {
			event.preventDefault();
			const t = event.touches;
			if (t.length === 2 && last) {
				const now = Math.hypot(t[0].clientX - t[1].clientX, t[0].clientY - t[1].clientY), at = middle(t);
				const [x, y] = this.gui.view.translate;
				this.gui.view.translate = [x + at.clientX - last.clientX, y + at.clientY - last.clientY];
				this.zoom(now / apart, at);
				apart = now;
				last = at;
			} else if (held) {
				if (!held.moving && Math.hypot(t[0].clientX - held.start.clientX, t[0].clientY - held.start.clientY) < 6) return;
				if (!held.moving) as_mouse('mousedown', held.start, held.target);
				held.moving = true;
				as_mouse('mousemove', t[0], held.target);
			}
		}, { passive: false });
		const end = (event) => {
			if (held?.moving) { as_mouse('mouseup', event.changedTouches[0], svg); event.preventDefault(); }
			held = last = null;
		};
		svg.addEventListener('touchend', end);
		svg.addEventListener('touchcancel', end);
	}

	zoom(factor, at = null) {
		const box = this.gui.svg.getBoundingClientRect(), { view } = this.gui;
		const x = at ? at.clientX - box.left : box.width / 2, y = at ? at.clientY - box.top : box.height / 2;
		const scale = Math.max(1.5, Math.min(40, view.scale * factor)), by = scale / view.scale;
		view.translate = [x - (x - view.translate[0]) * by, y - (y - view.translate[1]) * by];
		view.scale = scale;
		this.gui.set_transform();
	}

	/** Shows all of the drawing. */
	fit() {
		const box = this.gui.drawing.getBBox(), { clientWidth: w, clientHeight: h } = this.gui.svg.parentElement;
		if (!box.width || !w) return;
		const tools = 60, scale = Math.max(1.5, Math.min(12, (w - tools - 16) / box.width, (h - 32) / box.height));
		this.gui.set_view({ scale, translate: [tools + (w - tools - 16 - box.width * scale) / 2 - box.x * scale, (h - box.height * scale) / 2 - box.y * scale] });
		this.fitted = JSON.stringify(this.gui.get_view());
		this.watch ??= new ResizeObserver(() => { if (this.fitted === JSON.stringify(this.gui.get_view())) this.fit(); });      // until somebody moves it
		this.watch.observe(this.gui.svg.parentElement);
	}

	/** Draws the model anew; the view stays. */
	redraw() {
		const view = this.gui.get_view();
		this.gui.clear();
		this.model.states().filter((s) => s !== '__top__').map((s) => this.render_state(s));
		this.model.transitions().map((t) => this.render_transition(t));
		this.gui.set_view(view);
		this.model.ack_changes();
		this.state = this.idle_state;
		this.gui.set_cursor('');
		this.marked = [];
		this.mark();
	}

	/** Selection, running states, the transition taken last. */
	mark() {
		for (const [part, name] of this.marked) (part.remove_border_class || part.remove_handle_class)?.call(part, name);
		this.marked = [];
		const put = (part, name) => { if (part) { (part.add_border_class || part.add_handle_class).call(part, name); this.marked.push([part, name]); } };
		const { type, id } = this.editor.selection, { active, transition } = this.editor.running;
		for (const state of active) put(this.gui.states[state], 'state_border_debug_active');
		for (const way of Object.keys(this.editor.panels?.ways || {})) if (way !== transition) put(this.gui.paths[way], 'transition_handle_ready');
		put(this.gui.paths[transition], 'transition_handle_taken');
		if (type === 'transition') put(this.gui.paths[id], 'transition_handle_highlight_edit');
		else if (type) put(this.gui.states[id], 'state_border_highlight');
		for (const state of this.model.selection) put(this.gui.states[state], 'state_border_highlight');
	}

	dispatch(event, data) {
		const start_state = this.state;
		this.state(event, data);
		this.push_transition_changes_to_gui();
		this.push_state_changes_to_gui();
		this.model.ack_changes();
		if (this.state === this.idle_state && this.state !== start_state) {
			this.editor.tool('');
			this.editor.changed();
		}
	}

	/** The tools of the toolbar: state, initial, transition, delete; "" puts the tool away. */
	use(tool) {
		if (this.state !== this.idle_state) this.dispatch('KEYDOWN', { code: 'Escape', preventDefault() {} });
		this.placing = tool === 'state' || tool === 'initial' ? tool : '';
		if (tool === 'transition') this.state = this.select_tr_start_state;
		if (tool === 'delete') {
			this.state = this.delete_st_or_tr_state;
			this.model.transitions().map((t) => this.gui.redraw_path_change_line_color(t, true));
		}
		this.gui.set_cursor(tool ? 'crosshair' : '');
	}

	place(kind, pos) {
		if (kind === 'state') this.model.make_new_state(pos);
		else this.model.make_new_initial_state(pos);
		this.dispatch('NOTHING');
		this.editor.tool('');
		this.editor.changed();
	}

	key(event) {
		if (this.state !== this.idle_state) {
			this.dispatch('KEYDOWN', event);
			return true;
		}
		if (event.ctrlKey || event.metaKey || event.altKey) return false;
		if (event.key === 's') this.place('state', [...this.mouse_pos]);
		else if (event.key === 'i') this.place('initial', [...this.mouse_pos]);
		else if (event.key === 't') this.editor.tool('transition');
		else if (event.key === 'Delete' || event.key === 'd') { if (this.editor.selection.type) this.editor.remove(); else this.editor.tool('delete'); } else if (event.key === 'f') this.fit();
		else return false;
		return true;
	}

	idle_state(event, data) {
		const type = (on) => data.event.stopPropagation() || on;
		switch (event) {
			case 'STATE_HEADER_M_DOWN':
			case 'STATE_HEADER_SHIFT_M_DOWN':
				if (this.placing || data.event.button) break;
				this.state_drag_start(data.event, data.id, event === 'STATE_HEADER_M_DOWN');
				this.state = this.state_dragging_state;
				break;
			case 'STATE_RESIZE':
				this.state_resize_start(data.event, data.id);
				this.state = this.state_resizing_state;
				break;
			case 'TR_M_DOWN':
				if (this.editor.panels.firing) break;               // the click takes it
				this.trans_drag_start(data.event, data.id);
				this.state = this.transition_dragging_state;
				break;
			case 'TR_LABEL_M_DOWN':
				if (this.editor.panels.firing) { data.event.stopPropagation(); this.editor.panels.clicked({ transition: data.id }); break; }
				this.trans_label_drag_start(data.event, data.id);
				this.state = this.transition_label_dragging_state;
				break;
			case 'TR_DBLCLICK':
				if (this.editor.panels.firing) break;
				this.trans_split(data.event, data.id);
				this.editor.changed();
				break;
			case 'TXT_CLICK':
				if (this.placing) break;
				data.event.stopPropagation();
				this.editor.select({ type: 'name', id: data.event.target.firstChild.textContent });
				break;
			case 'TR_CLICK':
				if (this.editor.panels.clicked({ transition: data.id })) { data.event.stopPropagation(); break; }
				this.editor.select({ type: type('transition'), id: data.id });
				break;
			case 'STATE_HEADER_CLICK':
				if (this.placing) break;
				this.editor.select({ type: type('state'), id: data.id });
				break;
			case 'STATE_HEADER_CTRL_CLICK':
				data.event.stopPropagation();
				this.editor.select(null);
				this.model.select_state(data.id);
				this.mark();
				break;
			case 'TR_SHIFT_CLICK':
				this.model.transition_restart_from_pos(data.id, this.gui.get_absolute_pos(data.event));
				this.gui.set_cursor('crosshair');
				this.gui.paths[data.id].add_handle_class('transition_handle_highlight_draw');
				this.tr_draw_data.trans_id = data.id;
				this.state = this.transition_drawing_state;
				break;
			case 'DRAWING_CTRL_MDOWN':
				this.state_drag_start(data, '__top__', true);
				this.state = this.state_dragging_state;
				break;
			case 'CLICK':
				if (this.placing) return this.place(this.placing, this.gui.get_absolute_pos(data));
				this.model.drop_selection();
				this.editor.select(null);
				break;
		}
		return undefined;
	}

	push_transition_changes_to_gui() {
		this.model.changes.trans_new.map(d => this.render_transition(...d), this);

		this.model.changes.trans_redraw.map(d => {
			const [tr_id, tr] = d;
			this.gui.redraw_path_with_arrow(tr_id, tr.vertices, tr.label, tr.label_pos);
		}, this);

		this.model.changes.trans_set_label.map(d => this.gui.paths[d[0]].set_label(this.model.chop_text(d[1].label)), this);

		this.model.changes.trans_del.map(d => this.gui.delete_transition(d[0]), this);

		this.model.changes.trans_set_label_pos.map(d => this.gui.paths[d[0]].set_label_pos(d[1]), this);
	}

	push_state_changes_to_gui() {
		this.model.changes.state_new.map(d => this.render_state(...d), this);
		this.model.changes.state_del.map(d => this.gui.delete_state(d[0]), this);
		this.model.changes.state_move.map(d => this.gui.states[d[0]]?.move(d[1].pos), this);
		this.model.changes.state_resize.map(d => this.gui.states[d[0]]?.resize(d[1].size), this);
		this.model.changes.state_set_text.map(d => this.gui.states[d[0]]?.set_text(d[1].text.map(this.model.chop_text, this.model),), this);
		this.model.changes.state_set_title.map(d => this.gui.states[d[0]]?.set_title(d[1].title), this);
	}

	select_tr_start_state(event, data) {
		switch (event) {
			case 'KEYDOWN':
				switch (data.code) {
					case 'Escape':
						this.gui.set_cursor('');
						this.state = this.idle_state;
						break;
				}
				break;

			case 'STATE_BORDER_CLICK':
				data.event.stopPropagation();
				const pos = this.gui.get_state_rel_pos(data.event, data.id);
				const tr_id = this.model.set_transition_start(data.id, pos);
				if (tr_id !== '') {
					this.tr_draw_data.trans_id = tr_id;
					this.render_transition(tr_id);
					this.state = this.transition_drawing_state;
					this.gui.paths[tr_id].add_handle_class('transition_handle_highlight_draw');
				}
				break;
		}
	}

	delete_st_or_tr_state(event, data) {
		switch (event) {
			case 'KEYDOWN':
				switch (data.code) {
					case 'Escape':
						this.leave_delete_state();
						break;
				}
				break;

			case 'TR_M_DOWN':								//deleting a transition
				this.model.delete_transition(data.id);
				this.leave_delete_state();
				break;

			case 'STATE_HEADER_M_DOWN':							//deleting a state
				this.model.delete_state(data.id);
				this.leave_delete_state();
				break;

			case 'STATE_HEADER_M_OVER':
				this.gui.states[data.id].add_border_class('state_border_deleting');
				break;

			case 'STATE_HEADER_M_LEAVE':
				this.gui.states[data.id].remove_border_class('state_border_deleting');
				break;
		}
	}

	leave_delete_state() {
		this.gui.set_cursor('');
		this.state = this.idle_state;
		this.model.transitions().map(t => this.gui.redraw_path_change_line_color(t, false));
	}

	transition_drawing_state(event, data) {
		switch (event) {
			case 'KEYDOWN':
				switch (data.code) {
					case 'Escape':
						this.model.delete_transition(this.tr_draw_data.trans_id);
						this.gui.set_cursor('');
						this.state = this.idle_state;
						break;

					case 'Space':
						this.model.switch_transition_elbow(this.tr_draw_data.trans_id, this.mouse_pos);
						break;

					case 'Backspace':
						data.preventDefault();
						this.model.remove_transition_vertex(this.tr_draw_data.trans_id, this.mouse_pos);
						break;
				}
				break;

			case 'MOUSEMOVE':
				this.model.set_transition_endpoint(this.tr_draw_data.trans_id, this.mouse_pos);
				break

			case 'CLICK':
				this.model.add_transition_vertex(this.tr_draw_data.trans_id);
				break;

			case 'STATE_BORDER_CLICK':
				data.event.stopPropagation();
				const pos = this.gui.get_state_rel_pos(data.event, data.id);
				if (this.model.set_transition_end(this.tr_draw_data.trans_id, data.id, pos)) {
					this.gui.set_cursor('');
					this.state = this.idle_state;
					this.gui.paths[this.tr_draw_data.trans_id].remove_handle_class('transition_handle_highlight_draw');
				}
				break;
		}
	}

	transition_dragging_state(event, data) {
		switch (event) {
			case 'KEYDOWN':
				switch (data.code) {
					case 'Escape':
						this.gui.set_cursor('');
						this.state = this.idle_state;
						break;
				}
				break;

			case 'MOUSEMOVE':
				this.trans_drag(data);
				break

			case 'MOUSEUP':
				this.trans_drag_end(data);
				this.state = this.idle_state;
				break;
		}
	}

	transition_label_dragging_state(event, data) {
		switch (event) {
			case 'KEYDOWN':
				switch (data.code) {
					case 'Escape':
						this.gui.set_cursor('');
						this.state = this.idle_state;
						break;
				}
				break;

			case 'MOUSEMOVE':
				this.trans_label_drag(data);
				break

			case 'MOUSEUP':
				this.trans_label_drag_end(data);
				this.state = this.idle_state;
				break;
		}
	}

	state_resizing_state(event, data) {
		switch (event) {
			case 'KEYDOWN':
				switch (data.code) {
					case 'Escape':
						this.gui.set_cursor('');
						this.state = this.idle_state;
						break;
				}
				break;

			case 'MOUSEMOVE':
				this.state_resize(data);
				break

			case 'MOUSEUP':
				this.state_resize_end(data);
				this.state = this.idle_state;
				break;
		}
	}

	state_dragging_state(event, data) {
		switch (event) {
			case 'KEYDOWN':
				switch (data.code) {
					case 'Escape':
						this.gui.set_cursor('');
						this.state = this.idle_state;
						break;
				}
				break;

			case 'MOUSEMOVE':
				this.state_drag(data);
				break

			case 'MOUSEUP':
				this.state_drag_end(data);
				this.state = this.idle_state;
				break;
		}
	}

	state_drag_start(evt, state_id, drag_substates) {
		evt.preventDefault();
		const [ex, ey] = this.gui.get_absolute_pos(evt);
		const [sx, sy] = this.model.get_state(state_id).pos;
		this.drag_data.offset = [ex - sx, ey - sy];
		this.drag_data.state_id = state_id;
		this.drag_data.drag_substates = drag_substates;
	}

	state_resize_start(evt, state_id) {
		evt.preventDefault();

		this.resize_data.transitions = this.model.state_transitions(state_id);
		this.resize_data.state_id = state_id;
	}

	state_resize(evt) {
		evt.preventDefault();
		const state_id = this.resize_data.state_id;
		const size = this.gui.get_state_rel_pos(evt, state_id);
		this.model.resize_state(state_id, size);
	}

	state_resize_end(evt) {
		evt.preventDefault();
	}

	state_drag(evt) {
		evt.preventDefault();
		const [ex, ey] = this.gui.get_absolute_pos(evt);
		const [ox, oy] = this.drag_data.offset;
		const pos = [ex - ox, ey - oy];
		const state_id = this.drag_data.state_id;
		this.model.move_state(state_id, pos, this.drag_data.drag_substates);
	}

	state_drag_end(evt) {
		evt.preventDefault();
		this.model.update_parents();
	}

	render_state(state_id, state_data = null) {
		const state = state_data !== null ? state_data : this.model.get_state(state_id);

		const params = {
			id: state_id,
			title: state.title,
			pos: state.pos,
			size: state.size,
			strings: state.text.map(this.model.chop_text, this.model),
			type: state.type,
			text_height: this.model.options.text_height,
			on_header_mouse_down: evt => {
				if (evt.shiftKey) {
					this.dispatch('STATE_HEADER_SHIFT_M_DOWN', { event: evt, id: state_id });
				}
				else {
					this.dispatch('STATE_HEADER_M_DOWN', { event: evt, id: state_id });
				}
			},
			on_header_click: evt => {
				if (evt.ctrlKey) {
					this.dispatch('STATE_HEADER_CTRL_CLICK', { event: evt, id: state_id })
				}
				else {
					this.dispatch('STATE_HEADER_CLICK', { event: evt, id: state_id })
				}
			},
			on_corner_mouse_down: evt => this.dispatch('STATE_RESIZE', { event: evt, id: state_id }),
			on_border_click: evt => this.dispatch('STATE_BORDER_CLICK', { event: evt, id: state_id }),
			on_header_mouse_over: evt => this.dispatch('STATE_HEADER_M_OVER', { event: evt, id: state_id }),
			on_header_mouse_leave: evt => this.dispatch('STATE_HEADER_M_LEAVE', { event: evt, id: state_id }),
			on_txt_click: evt => this.dispatch('TXT_CLICK', { event: evt }),
		};

		this.gui.render_state(params);
	}

	trans_drag_start(evt, trans_id) {
		evt.preventDefault();

		const p = this.gui.get_absolute_pos(evt);
		const line = this.model.transition_get_line_index(trans_id, p);

		this.drag_data.trans_id = trans_id;
		this.drag_data.line = line;
		this.drag_data.label_width = this.gui.get_path_label_size(trans_id)[0];
		this.gui.paths[trans_id].add_handle_class('transition_handle_highlight_drag');
		this.gui.set_cursor('grab');
	}

	trans_split(evt, trans_id) {
		evt.preventDefault();

		const p = this.gui.get_absolute_pos(evt);
		this.model.transition_split(trans_id, p);
	}

	trans_drag(evt) {
		evt.preventDefault();

		const p = this.gui.get_absolute_pos(evt);
		const trans_id = this.drag_data.trans_id;
		const line = this.drag_data.line;
		this.model.transition_drag(trans_id, line, p, this.drag_data.label_width);
	}

	trans_drag_end(evt) {
		evt.preventDefault();
		this.model.simplify_tr_path(this.drag_data.trans_id);
		this.gui.paths[this.drag_data.trans_id].remove_handle_class('transition_handle_highlight_drag');
		this.gui.set_cursor('');
	}

	trans_label_drag_start(evt, trans_id) {
		evt.preventDefault();

		const [ex, ey] = this.gui.get_absolute_pos(evt);
		const [sx, sy] = this.model.get_transition(trans_id).label_pos;
		this.drag_data.offset = [ex - sx, ey - sy];
		this.drag_data.trans_id = trans_id;
		this.gui.set_cursor('grab');
	}

	trans_label_drag(evt) {
		evt.preventDefault();
		const [ex, ey] = this.gui.get_absolute_pos(evt);
		const [ox, oy] = this.drag_data.offset;
		const pos = [ex - ox, ey - oy];

		const trans_id = this.drag_data.trans_id;
		this.model.transition_label_drag(trans_id, pos);
	}

	trans_label_drag_end(evt) {
		evt.preventDefault();
		this.gui.set_cursor('');
	}

	render_transition(trans_id, tr_data = null) {
		const tr = tr_data !== null ? tr_data : this.model.get_transition(trans_id);

		const params = {
			id: trans_id,
			vertices: tr.vertices,
			label: this.model.chop_text(tr.label),
			label_pos: tr.label_pos,
			on_mousedown: evt => this.dispatch('TR_M_DOWN', { event: evt, id: trans_id }),
			on_dblclick: evt => this.dispatch('TR_DBLCLICK', { event: evt, id: trans_id }),
			on_click: evt => {
				if (evt.shiftKey) {
					this.dispatch('TR_SHIFT_CLICK', { event: evt, id: trans_id });
				}
				else {
					this.dispatch('TR_CLICK', { event: evt, id: trans_id });
				}
			},
			on_label_mousedown: evt => this.dispatch('TR_LABEL_M_DOWN', { event: evt, id: trans_id }),
			on_txt_click: evt => this.dispatch('TXT_CLICK', { event: evt })
		};

		this.gui.render_transition(params);
	}
}
