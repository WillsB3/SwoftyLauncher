//! Route the native pause-list entry to the opted-in addon settings pages.
use super::{SESSION_MENU, home::event_mut};
use crate::Result;
use crate::ui::node::*;

pub const PAUSE_UI: &str = "eaid://ui_package/screens/pause.ui";
const ROW: &str = "swofty_session_settings";
pub const PAUSE_LABEL: &str = "lng_swofty_pause_addon_settings";
const SELECT: &str = "swofty_addon_select";
const FOCUS: &str = "swofty_addon_focus";

pub fn pause_menu(data: &[u8]) -> Result<Vec<u8>> {
    edit(data, |p| {
        let screen = first_screen(p)?;
        if screen.name() != "pause" {
            return Err(err("the pause screen file does not hold pause"));
        }
        let content = screen.child_mut("content")?;
        let stock = content.child_mut("options_spawner")?;
        event_mut(stock, "select_pressed")?.push(sig(
            &format!("pause.content.{SELECT}"),
            "query",
            "select_pressed",
        ));
        let focus = format!("pause.content.{FOCUS}");
        stock.slot_mut(EVENTS)?.push(event(
            "child_focus_changed",
            vec![sig(&focus, "query", "child_focus_changed")],
        ));
        event_mut(stock, "spawned")?.push(sig(&focus, "query", "spawned"));
        let props = || {
            vec![
                ("value", prop(s(ROW), None)),
                ("dbEntry", prop(s("selected_option.context_path"), None)),
            ]
        };
        let mut select = node(
            SELECT,
            "SVCD",
            props(),
            vec![
                event(
                    "yes",
                    vec![
                        sig("pause.audio_theme_trigger", "confirm", "yes"),
                        sig_with("pause.Action", "route", "yes", &[("key", SESSION_MENU.into())]),
                    ],
                ),
                event("no", vec![]),
            ],
            &[],
            &[],
        );
        let mut focus = node(
            FOCUS,
            "SVCD",
            props(),
            vec![
                event("yes", vec![sig("pause.current_description", "hide", "yes")]),
                event(
                    "no",
                    vec![sig("pause.current_description_text_valid", "query", "no")],
                ),
            ],
            &[],
            &[],
        );
        fix_ids(&mut select, Some("pause.content"));
        fix_ids(&mut focus, Some("pause.content"));
        content.slot_mut(CHILDREN)?.extend([select, focus]);
        Ok(())
    })
}
