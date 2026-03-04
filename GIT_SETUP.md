# Git Repository Setup Guide

Follow these steps to create and push this project to a Git repository (GitHub, GitLab, etc.).

## Prerequisites

1. **Install Git**: Download from https://git-scm.com/downloads
2. **Create GitHub/GitLab account** (if using cloud hosting)
3. **Configure Git** (if not already done):
   ```bash
   git config --global user.name "Your Name"
   git config --global user.email "your.email@example.com"
   ```

## Step-by-Step Instructions

### Option 1: Create New Repository on GitHub/GitLab (Recommended)

#### Step 1: Initialize Local Git Repository

Open PowerShell or Command Prompt in the project directory:

```powershell
cd "C:\Users\Hadi\Downloads\SubGHz_Phy_PingPong_DualCore"
git init
```

#### Step 2: Add All Files

```powershell
git add .
```

#### Step 3: Create Initial Commit

```powershell
git commit -m "Initial commit: STM32WL55 REYAX LoRa transmitter with ADC sensor reading"
```

#### Step 4: Create Repository on GitHub/GitLab

1. Go to https://github.com (or your GitLab instance)
2. Click "New repository" or "+" → "New repository"
3. Name it (e.g., `stm32wl55-reyax-transmitter`)
4. **DO NOT** initialize with README, .gitignore, or license (we already have these)
5. Click "Create repository"

#### Step 5: Connect Local Repository to Remote

Copy the repository URL from GitHub/GitLab (e.g., `https://github.com/username/stm32wl55-reyax-transmitter.git`)

```powershell
git remote add origin https://github.com/username/stm32wl55-reyax-transmitter.git
```

Replace `username` and repository name with your actual values.

#### Step 6: Push to Remote

```powershell
git branch -M main
git push -u origin main
```

If prompted for credentials:
- **GitHub**: Use Personal Access Token (not password)
  - Create token: Settings → Developer settings → Personal access tokens → Generate new token
  - Select `repo` scope
- **GitLab**: Use your account password or Personal Access Token

---

### Option 2: Push to Existing Repository

If you already created a repository on GitHub/GitLab:

```powershell
cd "C:\Users\Hadi\Downloads\SubGHz_Phy_PingPong_DualCore"
git init
git add .
git commit -m "Initial commit: STM32WL55 REYAX LoRa transmitter with ADC sensor reading"
git remote add origin https://github.com/username/repository-name.git
git branch -M main
git push -u origin main
```

---

### Option 3: Using SSH (Alternative)

If you have SSH keys set up:

```powershell
git remote add origin git@github.com:username/repository-name.git
git push -u origin main
```

---

## Troubleshooting

### Authentication Issues

**GitHub:**
- Use Personal Access Token instead of password
- Token must have `repo` scope

**GitLab:**
- Use Personal Access Token or account password
- Token must have `write_repository` scope

### "Remote origin already exists"

If you get this error:
```powershell
git remote remove origin
git remote add origin https://github.com/username/repository-name.git
```

### "Failed to push some refs"

If remote has commits you don't have:
```powershell
git pull origin main --allow-unrelated-histories
git push -u origin main
```

### Large Files Warning

If you get warnings about large files:
- Check `.gitignore` is working (build files should be ignored)
- If needed, remove large files:
  ```powershell
  git rm --cached path/to/large/file
  git commit -m "Remove large file"
  ```

---

## Future Updates

After making changes to the code:

```powershell
git add .
git commit -m "Description of changes"
git push
```

---

## Quick Reference Commands

```powershell
# Check status
git status

# See what files changed
git diff

# View commit history
git log

# Create new branch
git checkout -b feature-name

# Switch branches
git checkout main

# Pull latest changes
git pull
```

---

## Repository Structure

After pushing, your repository should contain:
- `README.md` - Project documentation
- `.gitignore` - Git ignore rules
- `CM4/` - Main application code
- `CM0PLUS/` - Radio handling code
- `Common/` - Shared code
- `STM32CubeIDE/` - IDE project files (if not ignored)
- Other STM32CubeWL files
