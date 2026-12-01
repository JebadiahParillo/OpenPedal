# Architecture: <app name>

- From: docs/brief.md and docs/pitches/<slug>.md
- Verified on: <date> (see the table at the end)

## Shape of the system

<A Mermaid flowchart: the parts, what each owns, and the arrows between
them. Five boxes or fewer for an MVP. Phase 4 copies it into docs/.>

```mermaid
flowchart LR
  user([User]) --> client[Client]
  client --> server[Server]
  server --> db[(Storage)]
  server --> api[Outside service]
```

## Stack

| Part | Choice | Why | Rejected |
| ---- | ------ | --- | -------- |

## Data

<The few things the app stores, their fields, and where they live.>

## Outside services

| Service | Used for | Limits and cost | Sandbox? | Verified |
| ------- | -------- | --------------- | -------- | -------- |

## Seams and the done check

<Where tests plug in (the highest seam per part), and the one command that
proves the walking skeleton works end to end.>

## Secrets and risk

<Which keys exist, where they're stored (never in the repo), what a bug
could cost, and the guard for it.>

## Deploy

<Where it runs, how CI deploys it, and how to roll back.>
