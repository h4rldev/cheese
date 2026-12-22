#ifndef CHEESE_CORE_SELECTION_H
#define CHEESE_CORE_SELECTION_H

/***********************************/

#include <htils/basictypes.h>
#include <htils/string.h>

#include <cheese/types.h>

/***********************************/

/**
 * @brief Pointer-capture id reserved for a text selection drag.
 * @details Distinct from any semantics id, so the selection pass can tell its
 * own drag apart from a widget capture in @ref cheese_t.active_id.
 */
#define CHEESE_SELECTION_ID (~(u64)0)

//
//
//

/**
 * @brief Record a selectable text run for this frame.
 * @details Called by @ref cheese_draw_text when the style in effect is
 * selectable (@ref cheese_style_get_selectable). Appends the run to the frame's
 * run list, then, when the current selection spans this run, draws the run's
 * part of the highlight behind the glyphs (so the highlight lags the pointer by
 * one frame). The span covers every run between its two endpoints in draw
 * order, so wrapped lines, table rows, and separate labels select as one flow.
 * A bidirectional run passes its layout, so the highlight is drawn per visual
 * run and pointer positions map through the visual order while the recorded
 * text and every byte offset stay logical.
 * The run list lives in the frame arena and is reset by @ref cheese_begin.
 *
 * @param cheese The cheese instance.
 * @param text Text being drawn; its bytes are copied into the frame arena so
 * the run stays valid for the frame's selection pass.
 * @param font Font the run is drawn with.
 * @param x Pen origin x of the run.
 * @param baseline Baseline y of the run.
 * @param layout The run's bidirectional layout, or null for one left-to-right
 * run.
 * @param direction The direction the run was drawn with; `AUTO` resolves to the
 * layout's paragraph base direction.
 * @param text_style The immutable text style snapshot the run was drawn with,
 * or null to resolve one from the current style.
 *
 * @pre @c cheese and @c text are non-null and @c text is non-empty.
 *
 * @see cheese_selection_update
 */
void cheese_selection_record(cheese_t *cheese, const string *text,
                             cheese_font_t *font, f32 x, f32 baseline,
                             const cheese_text_layout_t *layout,
                             cheese_text_direction_t direction,
                             const cheese_text_style_snapshot_t *text_style);

//
//
//

/**
 * @brief Run the per-frame selection pass.
 * @details Called by @ref cheese_end after the tree is drawn. Starts a
 * selection on a left press that no widget captured when the press lands
 * inside the selectable block around the nearest line (the union of the
 * touching line boxes, so a wrapped paragraph or a labelled group is one
 * block), or within one and a half line heights of that block. That covers a
 * line's margin, a card's padding, the gap between wrapped lines, the tail of
 * a ragged line, and the space just below the last line, while a press across
 * the window clears the selection instead of grabbing text. The anchor is the
 * text
 * position closest to the pointer. While the selection owns the capture a held
 * drag moves the focus the same way, so it extends across runs, into the gaps
 * around them, and across widgets. A single click anchors, a double click
 * selects the word, and a triple click the drawn line under the pointer. A
 * press when nothing is selectable clears the selection, and a selection whose
 * runs are no longer drawn clears on the next update. It copies the selection
 * to the clipboard on Ctrl+C while no widget owns the keyboard
 * (@ref cheese_t.edit_id).
 *
 * @param cheese The cheese instance.
 *
 * @see cheese_selection_record
 * @see cheese_selection_copy
 */
void cheese_selection_update(cheese_t *cheese);

//
//
//

/**
 * @brief Drop the current selection.
 * @details Clears both endpoints and releases the pointer if the selection
 * owned it.
 *
 * @param cheese The cheese instance.
 */
void cheese_selection_clear(cheese_t *cheese);

//
//
//

/**
 * @brief Whether a non-empty selection exists.
 * @details A selection whose anchor and focus resolve to the same byte is
 * active but empty, so it reports False here.
 *
 * @param cheese The cheese instance.
 *
 * @return True when the selection spans at least one character.
 */
b32 cheese_selection_active(const cheese_t *cheese);

//
//
//

/**
 * @brief Copy the current selection to the clipboard.
 * @details Copies the selected bytes of every run the span covers, in draw
 * order, joining consecutive runs with a newline. Does nothing when there is
 * no selection, no clipboard setter, or the span is empty.
 *
 * @param cheese The cheese instance.
 *
 * @return True when text was copied.
 */
b32 cheese_selection_copy(cheese_t *cheese);

//
//
//

/**
 * @brief Run one frame of pointer selection gestures over a text model.
 * @details Called once per frame by the owner of an editable field, after it
 * has claimed the pointer. A left press inside @p bounds anchors at the caret
 * nearest the pointer (Shift keeps the old anchor, extending), a double click
 * selects the word and a triple click the line; a press outside clears the
 * selection. While the button is held the focus follows the pointer, clamped
 * into the model, and a drag above or below @p bounds focuses the start or end
 * of the text. The model is never modified and no buffer, clipboard or undo
 * state is touched.
 *
 * @param cheese The cheese instance.
 * @param model  Layout callbacks; offsets are byte offsets into its text.
 * @param select Caller-owned selection state, updated in place.
 * @param bounds The field's rect, in local coordinates.
 *
 * @pre @p model provides @c line_of, @c caret_from_x and @c caret_move.
 *
 * @see cheese_text_select_draw
 */
void cheese_text_select_pointer(cheese_t *cheese,
                                const cheese_text_model_t *model,
                                cheese_text_select_t *select,
                                cheese_rect_t bounds);

//
//
//

/**
 * @brief Consume this frame's selection keys from the key-event list.
 * @details Applies every event @ref cheese_text_select_key_event accepts.
 * Intended for a caller that does not walk the events itself.
 *
 * @param cheese The cheese instance.
 * @param model  Layout callbacks.
 * @param select Caller-owned selection state, updated in place.
 *
 * @return True when at least one event was consumed.
 */
b32 cheese_text_select_key(cheese_t *cheese, const cheese_text_model_t *model,
                           cheese_text_select_t *select);

//
//
//

/**
 * @brief Consume one key event as a selection gesture.
 * @details Accepts Ctrl+A (select all), Shift+Left/Right (one codepoint),
 * Ctrl+Shift+Left/Right (one word) and Shift+Home/End (the line). The first
 * accepted event anchors at the current focus when no selection is active.
 * Callers that walk @ref cheese_t.key_events call this per event and skip the
 * event when it returns True.
 *
 * @param cheese The cheese instance.
 * @param model  Layout callbacks.
 * @param select Caller-owned selection state, updated in place.
 * @param event  The key event to test.
 *
 * @return True when the event was a selection gesture and was applied.
 */
b32 cheese_text_select_key_event(cheese_t *cheese,
                                 const cheese_text_model_t *model,
                                 cheese_text_select_t *select,
                                 const cheese_key_event_t *event);

//
//
//

/**
 * @brief Start (lower) byte offset of the selection.
 *
 * @param select The selection state.
 *
 * @return The lower endpoint, or 0 when no gesture has set the selection.
 */
u32 cheese_text_select_start(const cheese_text_select_t *select);

//
//
//

/**
 * @brief End (higher) byte offset of the selection.
 *
 * @param select The selection state.
 *
 * @return The higher endpoint, or 0 when no gesture has set the selection.
 */
u32 cheese_text_select_end(const cheese_text_select_t *select);

//
//
//

/**
 * @brief Whether the selection spans at least one byte.
 *
 * @param select The selection state.
 *
 * @return True when active with unequal endpoints.
 */
b32 cheese_text_select_has(const cheese_text_select_t *select);

//
//
//

/**
 * @brief Drop the selection and any drag in progress.
 * @details Also resets the multi-click counters, so a click right after an
 * outside press counts as a fresh single click.
 *
 * @param select The selection state.
 */
void cheese_text_select_clear(cheese_text_select_t *select);

//
//
//

/**
 * @brief Draw the selection highlight through a text model.
 * @details Fills the span between the endpoints line by line, using the
 * model's caret rects, so wrapped lines and backwards selections highlight
 * correctly. Does nothing without a non-empty selection.
 *
 * @param cheese The cheese instance.
 * @param model  Layout callbacks.
 * @param select The selection state.
 * @param color  Highlight color.
 *
 * @pre @p model provides @c caret_rect and @c line_range.
 */
void cheese_text_select_draw(cheese_t *cheese, const cheese_text_model_t *model,
                             const cheese_text_select_t *select,
                             cheese_color_t color);

#endif // !CHEESE_CORE_SELECTION_H
