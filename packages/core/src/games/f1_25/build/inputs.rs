use std::collections::BTreeMap;
use std::path::PathBuf;

use swofty_formats::gvdb::Gvdb;

use super::addons::{Gather, Gathered, experimental_features};
use super::buildhash::BuildHash;
use super::digests::Digests;
use super::hooks::Hooks;
use super::registry::replaced_operations;
use super::run::Run;
use super::setup::Setup;
use super::tracks::{Tracks, record_ui_lists};
use super::{Built, GVDB, Pipeline, picture, registry};
use crate::activation::handling::{self, HandlingMap};
use crate::activation::ui::{Lists, MapUi, stamp as ui_stamp};
use crate::addons::builtin::{CORE_ID, loader_dir};
use crate::addons::registry::Registry;
use crate::addons::settings::{SessionMod, SessionSettings};
use crate::asset::{AssetOp, ItemOp};
use crate::content::runtime_assets::Runtime;
use crate::content::shaders::BuildFiles;
use crate::game_folder::baseline::sha256_file;
use crate::manifest::{HudMfdRow, MfdRowIcon, MfdRowPage};
use crate::online::multiplayer::fingerprint;
use crate::row_ids::Overrides;
use crate::stdlib::deps::Std;
use crate::ui::{ERPS as MENU_ERPS, READS as MENU_READS, ui_file};
use crate::{Result, io_err};

// Give the two season packs one shared row. Leave it to the standalone add-on if that is still enabled.
fn classic_front_wing_row(session: &mut SessionSettings) {
    let enabled = |id| session.addons.iter().any(|a| a.enabled && a.id == id);
    if enabled("majorpayne8779.classic-front-wing")
        || !(enabled("swofty.swofty-seasons-2009") || enabled("swofty.swofty-seasons-2010"))
    {
        return;
    }
    if let Some(core) = session.addons.iter_mut().find(|a| a.enabled && a.id == CORE_ID) {
        core.mfd_rows.push(HudMfdRow {
            id: "classic_front_wing".into(),
            page: MfdRowPage::CarSettings,
            label: "FRONT WING".into(),
            values: vec!["NOT AVAILABLE".into()],
            default: 0,
            read_only: false,
            icon: Some(MfdRowIcon::Downforce),
        });
    }
}

/// Everything a build reads besides its ops, which its build hash is the digest of along with them.
pub(super) struct Inputs {
    pub tracks: Tracks,
    pub handling_maps: Vec<HandlingMap>,
    /// The livery archives, which wear the handling of the car they are for.
    pub liveries: Vec<handling::Livery>,
    /// The menu lists the track records' pictures go in.
    pub record_ui: Lists,
    /// What the build made of each addon, for its fingerprint.
    pub outputs: BTreeMap<String, fingerprint::Output>,
    /// The Driver Manager drivers each DB Editor package picks, by the package's name.
    pub driver_picks: Vec<(String, Vec<String>)>,
    pub hud_inputs: Vec<crate::hud::Input>,
    pub hud_slots: Vec<crate::hud::slots::SlotInput>,
    pub shader_files: BuildFiles,
    pub std_index: Option<crate::stdlib::index::Placed>,
    /// The record room a standard library addon asks the database for.
    pub room_asked: Option<usize>,
    /// A room launch's lent row ids, when they concern the addons on.
    pub lent_ids: Option<Overrides>,
    /// The game database the build edits: the original one.
    pub db_src: PathBuf,
    /// The in-game loader is there, so the launcher's menus are built.
    pub menus: bool,
    /// The careers the Resume Career list shows, when the list is on.
    pub resume_save: Option<crate::stdlib::careers::ListSave>,
    /// How many lines and warnings the build had before the ones a saved build keeps.
    pub saved_from: (usize, usize),
}

pub(super) fn stamp_resume_list(
    hash: &mut BuildHash,
    data: &std::path::Path,
    profile: &crate::profile::Profile,
    game: &crate::install::Game,
    wanted: bool,
) -> Result<Option<crate::stdlib::careers::ListSave>> {
    if !wanted {
        hash.update("resume list|off;");
        return Ok(None);
    }
    let careers = crate::stdlib::careers::data_path(data);
    let stamp = match careers.is_file() {
        true => careers_stamp(&careers)?,
        false => "absent".to_owned(),
    };
    let ids = match crate::stdlib::reports::found(data, Some(&game.dir), crate::stdlib::reports::IDS) {
        Some(p) => sha256_file(&p)?,
        None => "absent".to_owned(),
    };
    let launcher_saves = profile.launcher_saves && !profile.is_vanilla();
    let saved = crate::stdlib::careers::list_save(data, &profile.name, launcher_saves, game);
    hash.update(format!("resume list|{stamp}|{ids}|{};", saved.state()));
    Ok(Some(saved))
}

/// Fields of a career in the careers file that the core rewrites at the end of every session, even when no
/// career was played: they say when the list was last read, which no build output shows.
const CAREER_LISTING_FIELDS: [&str; 2] = ["listed_at", "listed_session"];

/// The SHA-256 of the careers file without [`CAREER_LISTING_FIELDS`], so a session that only listed the
/// careers leaves the build hash as it was; the file's bytes when it isn't the JSON expected.
fn careers_stamp(path: &std::path::Path) -> Result<String> {
    use sha2::Digest;
    let bytes = std::fs::read(path).map_err(crate::io_err(path))?;
    let Ok(mut doc) = serde_json::from_slice::<serde_json::Value>(&bytes) else {
        return Ok(crate::game_folder::baseline::hex(&sha2::Sha256::digest(&bytes)));
    };
    if let Some(careers) = doc.get_mut("careers").and_then(serde_json::Value::as_array_mut) {
        for career in careers.iter_mut().filter_map(serde_json::Value::as_object_mut) {
            for field in CAREER_LISTING_FIELDS {
                career.remove(field);
            }
        }
    }
    let canonical = serde_json::to_vec(&doc).expect("serialisable");
    Ok(crate::game_folder::baseline::hex(&sha2::Sha256::digest(
        &canonical,
    )))
}

impl Inputs {
    /// Reads every addon's ops into the planner and the rest of what the build reads, and names the
    /// build by the digest of it all.
    pub fn read<'a, 'p>(
        run: Run<'a>,
        setup: &'p Setup<'a>,
        registry: &Registry,
        hooks: &mut Hooks,
        std16: &mut BTreeMap<String, Std>,
        lent: bool,
        mut built: Built,
    ) -> Result<(Pipeline<'a, 'p>, Self)> {
        let (store, game, profile) = (run.store, run.game, run.profile);
        let (addons, p, on) = (run.addons, run.settings, run.on);
        let mut planner = setup.planner(run);
        let mut hash = BuildHash::with_digests(Digests::load(source_digests_path(store, profile)));
        setup.hash(&mut hash);
        let mut runtime = Runtime::new(planner.features());
        experimental_features(run, &mut built, &mut hash, &mut runtime);
        let shader_files = picture::grade(run, &mut built, &mut hash, &mut runtime)?;
        let replaced = replaced_operations(std16, loader_dir().as_deref());
        let mut gathered = Gather {
            run,
            registry,
            hooks,
            features: &setup.features,
            packages: &setup.packages,
            replaced: &replaced,
            planner: &mut planner,
            built: &mut built,
            hash: &mut hash,
        }
        .gather()?;
        registry::early_stage(run, std16, gathered.left_to_core, &mut built, &mut runtime);
        let head_puts = std::mem::take(&mut gathered.head_puts);
        let gathered_rest = gathered;
        if head_puts.pending() {
            let path = run.original(GVDB);
            let stock =
                crate::game_db::heads::labels(&Gvdb::parse(&std::fs::read(&path).map_err(io_err(&path))?)?);
            let added =
                crate::game_db::heads::ops(&head_puts.new_heads(&stock), &stock, head_puts.registered());
            hash.json(&added.ops);
            built
                .lines
                .extend(added.lines.iter().map(|(id, l)| format!("{}: {l}", run.name(id))));
            built.warnings.extend(
                added
                    .warnings
                    .iter()
                    .map(|(id, w)| format!("{}: {w}", run.name(id))),
            );
            for op in added.ops {
                planner.push(op);
            }
        }
        let mut fitted = Tracks::fit(run, &mut planner, &mut built, std16)?;
        // A track.add addon can request a broadcast without registering any records.
        runtime.assets.early_stage |= setup.loader.is_some() && super::broadcast::requested(&fitted.videos);
        let mods: Vec<SessionMod> = planner
            .take_items()
            .into_iter()
            .filter_map(|op| match op.op {
                AssetOp::Item(ItemOp::Show {
                    id,
                    name,
                    author,
                    version,
                    description,
                }) => Some(SessionMod {
                    id,
                    name,
                    version,
                    author,
                    description,
                }),
                _ => None,
            })
            .collect();
        fitted.take_slots(&planner, setup.exe_dir.as_deref(), setup.loader.is_some())?;
        fitted.hash(&mut hash, &game.dir)?;
        let resolve = |rel: &str| run.original(rel);
        let addon_dir = |id: &str| run.addon_dir(id);
        let handling::Read {
            maps: handling_maps,
            notes: handling_notes,
            liveries,
        } = {
            let dirs: Vec<(String, PathBuf)> =
                run.order.iter().map(|id| (id.clone(), addon_dir(id))).collect();
            let options = |addon: &str, name: &str| {
                let m = addons.get(addon)?;
                m.options.iter().find(|o| o.id == name).map(|o| on.value(p, m, o))
            };
            handling::read_maps(&dirs, &options)
        };
        built
            .warnings
            .extend(handling_notes.iter().map(|n| format!("handling: {n}")));
        if !handling_maps.is_empty() {
            let sources = handling::sources(&handling_maps, &resolve, &addon_dir);
            hash.update("handling before archive composition v1");
            hash.update(handling::stamp(&handling_maps, &sources)?);
        }
        let ui_maps: Vec<MapUi> = fitted.ui_maps();
        if !ui_maps.is_empty() {
            hash.update(ui_stamp(&ui_maps, &resolve)?);
        }
        let record_ui = record_ui_lists(&ui_maps, &fitted, &resolve, &mut built.warnings);
        let caches = Vec::new();
        let copy = crate::install::Source::detect(&game.dir);
        let mut session = match lent {
            true => store.session_settings_on(p, copy)?,
            false => store.session_settings_on(&store.profile(profile)?, copy)?,
        };
        if copy == crate::install::Source::Steam && game.identity.build_id == "26566308" {
            classic_front_wing_row(&mut session);
        }
        session.set_maps(
            fitted
                .kept
                .iter()
                .map(|(_, pkg, origin)| (pkg, origin.addon.as_str())),
        );
        session.set_mods(mods.into_iter());
        session.tile_images = crate::stdlib::tiles::image_places_in(
            run.order
                .iter()
                .map(|id| addon_dir(id))
                .collect::<Vec<_>>()
                .iter()
                .map(PathBuf::as_path),
        );
        hash.json(&session);
        let menus = loader_dir().is_some();
        let mut resume_save = None;
        if menus {
            let pause = if session.has_in_session_settings() {
                crate::ui::PAUSE_ERPS
            } else {
                &[]
            };
            for rel in MENU_ERPS.iter().chain(MENU_READS).chain(pause) {
                let p = resolve(&ui_file(rel));
                let meta = std::fs::metadata(&p).map_err(io_err(&p))?;
                hash.update(format!("{rel}|{}|{:?}", meta.len(), meta.modified().ok()));
            }
            resume_save = stamp_resume_list(
                &mut hash,
                &store.root,
                p,
                game,
                crate::stdlib::careers::resume_list_wanted(&store.config().launch.env),
            )?;
        }
        let db_src = run.original(GVDB);
        hash.update(sha256_file(&db_src)?);
        let order = run.manifests();
        hash.unread(store, game, &order, planner.erp_ops(), &resolve)?;
        let mut std_index = loader_dir()
            .is_some()
            .then(|| crate::stdlib::index::Index::plan(profile, run.order, run.addons, std16, addon_dir))
            .flatten();
        if loader_dir().is_some() {
            use crate::activation::ers;
            for (_, pkg, origin) in &fitted.kept {
                let Some(m) = addons.get(&origin.addon) else {
                    continue;
                };
                if let Some(text) = ers::deploy_profiles(&origin.addon, &pkg.track_code, &pkg.ers)? {
                    std_index
                        .get_or_insert_with(|| crate::stdlib::index::Placed::empty(profile, run.order))
                        .add_generated(m, &ers::deploy_profiles_file(&pkg.track_code), text);
                }
            }
        }
        if let Some(placed) = &std_index {
            hash.update(crate::stdlib::index::Index::stamp(placed)?);
            for id in run.order {
                for path in std16.get(id).into_iter().flat_map(|s| &s.files.missing) {
                    built.warnings.push(format!(
                        "{}: its registry data names {path}, which isn't a file or folder inside the addon; the game \
                         reports it missing",
                        addons[id].name
                    ));
                }
            }
        }
        let room_asked = std16
            .values()
            .any(|s| run.order.contains(&s.id) && s.is_std())
            .then(|| {
                crate::stdlib::room::asked(
                    crate::stdlib::reports::Room::read(&store.root, Some(&game.dir)).as_ref(),
                    profile,
                    run.order,
                )
            })
            .flatten();
        if let Some(asked) = room_asked {
            hash.update(format!("room {asked};"));
        }
        let core_left_out = crate::stdlib::reports::Conflicts::read(&store.root, Some(&game.dir))
            .map(|c| c.left_out)
            .unwrap_or_default();
        let core_warning = crate::stdlib::reports::left_out_warning(
            &core_left_out,
            &BTreeMap::new(),
            run.order,
            &|id: &str| run.name(id),
        );
        let lent_ids = crate::row_ids::lent().filter(|o| o.stamp(run.order).is_some());
        if let Some(stamp) = lent_ids.as_ref().and_then(|o| o.stamp(run.order)) {
            hash.update(stamp);
        }
        hash.save_digests();
        built.buildhash = hash.finish();
        built.overlay = store.overlay_dir(profile, &built.buildhash);
        built.warnings.extend(core_warning);
        let saved_from = (built.lines.len(), built.warnings.len());
        let Gathered {
            outputs,
            driver_picks,
            hud_inputs,
            hud_slots,
            ..
        } = gathered_rest;
        let inputs = Self {
            tracks: fitted,
            handling_maps,
            liveries,
            record_ui,
            outputs,
            driver_picks,
            hud_inputs,
            hud_slots,
            shader_files,
            std_index,
            room_asked,
            lent_ids,
            db_src,
            menus,
            resume_save,
            saved_from,
        };
        let pipeline = Pipeline {
            run,
            planner,
            runtime,
            built,
            session,
            caches,
        };
        Ok((pipeline, inputs))
    }
}

/// Where a profile's small build sources' digests are kept between its builds.
/// Where the reply of `addon`'s build hook is kept for the profile's next build.
pub(super) fn hook_reply_path(store: &crate::store::Store, profile: &str, addon: &str) -> PathBuf {
    store
        .root
        .join("state")
        .join("profiles")
        .join(profile)
        .join("hooks")
        .join(format!("{addon}.json"))
}

pub(super) fn source_digests_path(store: &crate::store::Store, profile: &str) -> PathBuf {
    store
        .root
        .join("state")
        .join("profiles")
        .join(profile)
        .join("source-digests.json")
}

#[cfg(test)]
mod careers_stamp_tests {
    use super::careers_stamp;

    fn stamp_of(text: &str) -> String {
        use std::sync::atomic::{AtomicUsize, Ordering};
        static N: AtomicUsize = AtomicUsize::new(0);
        let dir = std::env::temp_dir().join(format!(
            "swofty-careers-stamp-{}-{}",
            std::process::id(),
            N.fetch_add(1, Ordering::Relaxed)
        ));
        std::fs::create_dir_all(&dir).unwrap();
        let path = dir.join("index.json");
        std::fs::write(&path, text).unwrap();
        let stamp = careers_stamp(&path).unwrap();
        std::fs::remove_dir_all(&dir).ok();
        stamp
    }

    #[test]
    fn a_session_that_only_listed_the_careers_keeps_the_stamp() {
        let before = r#"{"version":1,"careers":[{"career":"a","last_played":5,"listed_at":100,"listed_session":"90"}]}"#;
        let after = r#"{"version":1,"careers":[{"career":"a","last_played":5,"listed_at":200,"listed_session":"190"}]}"#;
        assert_eq!(stamp_of(before), stamp_of(after));
    }

    #[test]
    fn a_career_played_again_changes_the_stamp() {
        let before = r#"{"version":1,"careers":[{"career":"a","last_played":5,"listed_at":100}]}"#;
        let after = r#"{"version":1,"careers":[{"career":"a","last_played":6,"listed_at":100}]}"#;
        assert_ne!(stamp_of(before), stamp_of(after));
    }

    #[test]
    fn a_file_that_isnt_json_is_stamped_by_its_bytes() {
        assert_ne!(stamp_of("not json"), stamp_of("not json!"));
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::manifest::AddonManifest;
    use crate::profile::Profile;

    #[test]
    fn classic_front_wing_has_one_row_for_both_seasons_and_defers_to_the_standalone_addon() {
        let shared = "majorpayne8779.classic-front-wing";
        let years = ["swofty.swofty-seasons-2009", "swofty.swofty-seasons-2010"];
        let mut installed = BTreeMap::from([(CORE_ID.to_owned(), crate::addons::builtin::core_manifest())]);
        for id in years.into_iter().chain([shared]) {
            let manifest = AddonManifest::parse(&format!(
                r#"{{"schema_version":1,"id":"{id}","name":"Wing test","version":"1.0.0","author":"Swofty","compat":{{"game":"f1_25"}}}}"#
            ))
            .unwrap();
            installed.insert(id.to_owned(), manifest);
        }
        let count = |profile: &Profile| {
            let mut session = SessionSettings::build(profile, &installed, None).unwrap();
            classic_front_wing_row(&mut session);
            session
                .addons
                .iter()
                .flat_map(|addon| &addon.mfd_rows)
                .filter(|row| row.id == "classic_front_wing")
                .count()
        };
        let mut profile = Profile::new("classic-wing");
        assert_eq!(count(&profile), 0);
        for id in years {
            profile.set_enabled(id, true).unwrap();
            assert_eq!(count(&profile), 1);
        }
        profile.set_enabled(shared, true).unwrap();
        assert_eq!(count(&profile), 0);
    }
}
