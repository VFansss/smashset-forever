# Repository Rulesets

Versioned copies of the GitHub rulesets active on this repository. GitHub does **not** read these files
automatically: they are the source of truth for (re)applying the rules here or on another repository.

| File | Applies to | Effect | Bypass |
| :--- | :--- | :--- | :--- |
| `master-no-force-push-or-delete.json` | default branch | Blocks force pushes and branch deletion | Nobody |
| `master-require-pr.json` | default branch | Changes must go through a pull request | Repository admins |
| `release-tags-immutable.json` | `refs/tags/v*` | Release tags cannot be moved or deleted | Nobody |
| `release-tags-owner-only.json` | `refs/tags/v*` | Only admins can create release tags | Repository admins |

Rules with no bypass also stop the owner (accident protection). For a genuine emergency, temporarily disable the
ruleset in **Settings → Rules → Rulesets**, fix, then re-enable it.

## Apply / re-apply

```bash
# New repository (creates each ruleset):
for f in .github/rulesets/*.json; do gh api -X POST repos/<owner>/<repo>/rulesets --input "$f"; done

# Update an existing ruleset after editing its file:
gh api repos/<owner>/<repo>/rulesets --jq '.[] | "\(.id) \(.name)"'
gh api -X PUT repos/<owner>/<repo>/rulesets/<id> --input .github/rulesets/<file>.json
```

Alternatively: **Settings → Rules → Rulesets → New ruleset → Import a ruleset** and pick the JSON file.

When `ci.yml` exists, add a `required_status_checks` rule to `master-require-pr.json` and re-apply it.
