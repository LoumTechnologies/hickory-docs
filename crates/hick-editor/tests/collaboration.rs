#![cfg(feature = "collaboration")]

use hick_editor::{
    EditError, Snapshot,
    collaboration::{Affinity, Collaboration, CollaborationError},
};
use yrs::{
    Any, Doc, GetString, OffsetKind, Options, ReadTxn, StateVector, Text, Transact, Update,
    updates::decoder::Decode,
};

fn read(source: &Snapshot) -> String {
    source.chunks(0..source.len_bytes()).unwrap().collect()
}

#[test]
fn grouped_edits_refuse_partial_writes_and_converge_as_one_update() {
    let mut left = Collaboration::with_client_id(7);
    let mut right = Collaboration::with_client_id(9);
    let source = "a😀z\r\nsecond\r\n";
    let seed = left.replace(&left.snapshot(), 0..0, source).unwrap();
    right.apply(&seed.update).unwrap();
    let base = left.snapshot();
    let vector = left.state_vector().unwrap();
    for invalid in [[(0..1, "!"), (2..5, "split")], [(0..5, "!"), (1..5, "overlap")]] {
        assert_eq!(
            left.replace_many(&base, &invalid),
            Err(CollaborationError::Edit(EditError::InvalidRange))
        );
        assert!(base.same_revision(&left.snapshot()));
        assert_eq!(left.state_vector().unwrap(), vector);
    }
    assert!(left.replace_many(&base, &[(0..0, "")]).unwrap().is_empty());
    assert!(base.same_revision(&left.snapshot()));

    let second = source.find("second").unwrap();
    let group = left
        .replace_many(&base, &[(1..5, "é"), (second..second, "X"), (second..second, "Y")])
        .unwrap();
    assert_eq!(read(&left.snapshot()), "aéz\r\nXYsecond\r\n");
    assert_eq!(
        left.replace_many(&base, &[(0..1, "stale")]),
        Err(CollaborationError::Edit(EditError::StaleSnapshot))
    );

    let end = source.len();
    let concurrent = right.replace(&right.snapshot(), end..end, "🐝").unwrap();
    right.apply(&group).unwrap();
    left.apply(&concurrent.update).unwrap();
    assert_eq!(read(&right.snapshot()), "aéz\r\nXYsecond\r\n🐝");
    assert_eq!(read(&left.snapshot()), read(&right.snapshot()));
    assert!(right.apply(&group).unwrap().is_empty());
}

#[cfg(not(target_family = "wasm"))]
#[test]
fn local_undo_keeps_peer_text_between_the_reverted_characters() {
    let mut local = Collaboration::with_client_id(10);
    let mut peer = Collaboration::with_client_id(20);
    local.enable_local_history();
    let seed = peer.replace(&peer.snapshot(), 0..0, "🐝\r\n").unwrap();
    local.apply(&seed.update).unwrap();
    assert!(!local.can_replay_history(true));

    let first = local.replace(&local.snapshot(), 0..0, "a").unwrap();
    peer.apply(&first.update).unwrap();
    assert_eq!(read(&peer.snapshot()), "a🐝\r\n");
    let second = local
        .replace_in_history_group(&local.snapshot(), 1..1, "b", true)
        .unwrap();
    peer.apply(&second.update).unwrap();
    let interleaved = peer.replace(&peer.snapshot(), 1..1, "é").unwrap();
    local.apply(&interleaved.update).unwrap();
    let merged = local.snapshot();
    assert_eq!(read(&merged), "aéb🐝\r\n");

    let undo = local.replay_history(true).unwrap();
    peer.apply(&undo).unwrap();
    assert_eq!(read(&local.snapshot()), "é🐝\r\n");
    assert!(local.snapshot().same_text(&peer.snapshot()));
    assert!(local.replay_history(true).unwrap().is_empty());
    let redo = local.replay_history(false).unwrap();
    peer.apply(&redo).unwrap();
    assert_eq!(read(&local.snapshot()), "aéb🐝\r\n");
    assert!(local.snapshot().same_text(&peer.snapshot()));
}

#[test]
fn room_confirmation_requires_the_delete_set_as_well_as_clocks() {
    let mut local = Collaboration::with_client_id(10);
    let mut server = Collaboration::with_client_id(20);
    let seed = server.replace(&server.snapshot(), 0..0, "abc").unwrap();
    local.apply(&seed.update).unwrap();
    let before = local.state_vector().unwrap();
    let edit = local.replace(&local.snapshot(), 1..2, "").unwrap();
    assert_eq!(before, local.state_vector().unwrap());
    assert!(!local.history_confirmed_by(&server.update_since(&[]).unwrap()).unwrap());
    server.apply(&edit.update).unwrap();
    assert!(local.history_confirmed_by(&server.update_since(&[]).unwrap()).unwrap());
    assert!(!local.history_confirmed_by(&server.update_since(&before).unwrap()).unwrap());
}

#[test]
fn concurrent_actors_converge_and_sync_with_plain_y_text() {
    let mut left = Collaboration::new();
    let mut right = Collaboration::new();
    let seed = left.replace(&left.snapshot(), 0..0, "a😀z\r\n").unwrap();
    right.apply(&seed.update).unwrap();
    let old = left.snapshot();

    let a = left.replace(&old, 1..5, "é").unwrap();
    let b = right.replace(&right.snapshot(), 5..5, "🐾").unwrap();
    left.apply(&b.update).unwrap();
    right.apply(&a.update).unwrap();
    let merged = read(&left.snapshot());
    assert!(matches!(merged.as_str(), "aé🐾z\r\n" | "a🐾éz\r\n"));
    assert_eq!(read(&right.snapshot()), merged);
    assert_eq!(read(&old), "a😀z\r\n");
    assert!(matches!(
        left.replace(&old, 0..0, "stale"),
        Err(CollaborationError::Edit(EditError::StaleSnapshot))
    ));

    let mut fresh = Collaboration::new();
    fresh
        .apply(&left.update_since(&fresh.state_vector().unwrap()).unwrap())
        .unwrap();
    assert_eq!(read(&fresh.snapshot()), read(&left.snapshot()));

    // The standalone Y.Text uses the same source field and UTF-16 coordinates
    // as Hickory's existing collaboration rooms.
    let plain = Doc::with_options(Options {
        offset_kind: OffsetKind::Utf16,
        ..Options::default()
    });
    let text = plain.get_or_insert_text("source");
    let update = left.update_since(&[]).unwrap();
    plain
        .transact_mut()
        .apply_update(Update::decode_v1(&update).unwrap())
        .unwrap();
    assert_eq!(text.get_string(&plain.transact()), read(&left.snapshot()));
    let from_plain = {
        let mut txn = plain.transact_mut();
        text.insert(&mut txn, 4, "!");
        txn.encode_update_v1()
    };
    left.apply(&from_plain).unwrap();
    assert_eq!(read(&left.snapshot()), merged.replace('z', "!z"));
}

#[test]
fn history_tokens_follow_joined_actions_and_actual_skipped_replay() {
    let mut local = Collaboration::with_client_id(10);
    let mut peer = Collaboration::with_client_id(20);
    local.enable_local_history();
    let seed = peer.replace(&peer.snapshot(), 0..0, "z\r\n").unwrap();
    local.apply(&seed.update).unwrap();
    assert_eq!(local.history_token(true), 0);
    assert_eq!(local.replayed_history_token(), 0);
    let first = local.replace(&local.snapshot(), 0..0, "a").unwrap();
    peer.apply(&first.update).unwrap();
    let a = local.history_token(true);
    assert_ne!(a, 0);
    let joined = local
        .replace_in_history_group(&local.snapshot(), 1..1, "b", true)
        .unwrap();
    peer.apply(&joined.update).unwrap();
    assert_eq!(local.history_token(true), a);
    let second = local.replace(&local.snapshot(), 2..2, "c").unwrap();
    peer.apply(&second.update).unwrap();
    let c = local.history_token(true);
    assert_ne!(a, c);
    assert_ne!(c, 0);
    // The newest local action no longer has any live content to undo.
    let removed = peer.replace(&peer.snapshot(), 2..3, "").unwrap();
    local.apply(&removed.update).unwrap();
    assert_eq!(local.history_token(true), c);
    let undo = local.replay_history(true).unwrap();
    peer.apply(&undo).unwrap();
    assert_eq!(read(&local.snapshot()), "z\r\n");
    assert_eq!(local.replayed_history_token(), a);
    assert_eq!(local.history_token(false), a);
    let redo = local.replay_history(false).unwrap();
    peer.apply(&redo).unwrap();
    assert_eq!(read(&local.snapshot()), "abz\r\n");
    assert_eq!(local.replayed_history_token(), a);
    assert_eq!(local.history_token(true), a);
    assert!(local.snapshot().same_text(&peer.snapshot()));
    assert!(local.replay_history(false).unwrap().is_empty());
    assert_eq!(local.replayed_history_token(), 0);
    local.replay_history(true).unwrap();
    let branch = local.replace(&local.snapshot(), 0..0, "new").unwrap();
    assert!(!branch.update.is_empty());
    assert_ne!(local.history_token(true), a);
    assert_ne!(local.history_token(true), c);
    assert_eq!(local.history_token(false), 0);
}

#[test]
fn out_of_order_and_duplicate_updates_keep_the_published_revision() {
    let mut actor = Collaboration::new();
    let a = actor
        .replace(&actor.snapshot(), 0..0, "a😀")
        .unwrap()
        .update;
    let b = actor.replace(&actor.snapshot(), 5..5, "b").unwrap().update;
    let mut replica = Collaboration::new();
    let initial = replica.snapshot();

    assert!(replica.apply(&b).unwrap().is_empty());
    assert_eq!(read(&replica.snapshot()), "");
    let changes = replica.apply(&a).unwrap();
    assert!(!changes.is_empty());
    assert_eq!(read(&replica.snapshot()), "a😀b");
    assert!(replica.apply(&b).unwrap().is_empty());
    assert_eq!(read(&initial), "");
    let current = replica.snapshot();
    assert!(replica.apply(&[255]).is_err());
    assert!(
        replica
            .replace(&current, 6..6, "")
            .unwrap()
            .update
            .is_empty()
    );
}

#[test]
fn incompatible_updates_never_publish_partial_source() {
    let mut replica = Collaboration::new();
    let host = Doc::new();
    let text = host.get_or_insert_text("source");
    text.insert(&mut host.transact_mut(), 0, "saved");
    replica
        .apply(&host.transact().encode_diff_v1(&StateVector::default()))
        .unwrap();
    let update = {
        let mut txn = host.transact_mut();
        text.insert(&mut txn, 0, "before ");
        text.insert_embed(&mut txn, 0, Any::Bool(true));
        txn.encode_update_v1()
    };

    assert_eq!(
        replica.apply(&update),
        Err(CollaborationError::IncompatibleSource)
    );
    assert_eq!(read(&replica.snapshot()), "saved");
    assert_eq!(
        replica.update_since(&[]),
        Err(CollaborationError::NeedsResync)
    );
    assert!(matches!(
        replica.replace(&replica.snapshot(), 0..0, "edit"),
        Err(CollaborationError::NeedsResync)
    ));
}

#[test]
fn consumes_updates_emitted_by_javascript_yjs() {
    // Yjs 13.6.32. Client 42 populated 'source', then replaced the
    // emoji at UTF-16 [1, 3) with é inside one transaction.
    let seed = [
        1, 1, 42, 0, 4, 1, 6, 115, 111, 117, 114, 99, 101, 10, 65, 240, 159, 152, 128, 13, 10, 101,
        110, 100, 0,
    ];
    let replace = [1, 1, 42, 8, 196, 42, 2, 42, 3, 2, 195, 169, 1, 42, 1, 1, 2];
    let mut editor = Collaboration::new();

    editor.apply(&seed).unwrap();
    assert_eq!(read(&editor.snapshot()), "A😀\r\nend");
    editor.apply(&replace).unwrap();
    assert_eq!(read(&editor.snapshot()), "Aé\r\nend");
}

#[test]
fn presence_follows_concurrent_inserts_and_waits_for_unknown_history() {
    let mut sender = Collaboration::new();
    let seed = sender.replace(&sender.snapshot(), 0..0, "a😀z").unwrap();
    let source = sender.snapshot();
    let left = sender.anchor(&source, 5, Affinity::Left).unwrap();
    let right = sender.anchor(&source, 5, Affinity::Right).unwrap();
    let end = sender.anchor(&source, 6, Affinity::Right).unwrap();
    assert_eq!(sender.resolve_anchor(&left), Ok(Some(5)));
    assert_eq!(sender.resolve_anchor(&right), Ok(Some(5)));

    let mut receiver = Collaboration::new();
    assert_eq!(receiver.resolve_anchor(&left), Ok(None));
    receiver.apply(&seed.update).unwrap();
    receiver.replace(&receiver.snapshot(), 5..5, "é").unwrap();
    assert_eq!(receiver.resolve_anchor(&left), Ok(Some(5)));
    assert_eq!(receiver.resolve_anchor(&right), Ok(Some(7)));
    assert_eq!(receiver.resolve_anchor(&end), Ok(Some(8)));
}
